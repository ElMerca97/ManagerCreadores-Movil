#ifndef __ANDROID__
#include "music.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include <SDL2/SDL.h>
#include <boost/filesystem.hpp>
#include <boost/algorithm/string.hpp>

#include <algorithm>
#include <atomic>
#include <memory>
#include <mutex>
#include <random>
#include <thread>

#include "../main.hpp"

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

namespace Music {

  namespace {

    const char *DIR = "media/music";
    const float FADE_S = 0.8f; // fundido de silencio a volumen pleno (y al revés)

    // decodificación en un hilo aparte: un mp3 de 3 minutos tarda una fracción de segundo y no traba el menú
    struct Job {
      std::string file;
      std::vector<Sint16> pcm;
      int rate = 44100, channels = 2;
      bool ok = false;
      std::atomic<bool> done{false};
    };

    void Decode(Job &job) {
      CoInitializeEx(0, COINIT_MULTITHREADED);
      if (FAILED(MFStartup(MF_VERSION))) { job.done = true; return; }
      std::wstring path = (boost::filesystem::absolute(boost::filesystem::path(DIR) / job.file)).wstring();
      IMFSourceReader *r = 0;
      if (SUCCEEDED(MFCreateSourceReaderFromURL(path.c_str(), 0, &r))) {
        IMFMediaType *t = 0;
        MFCreateMediaType(&t);
        t->SetGUID(MF_MT_MAJOR_TYPE, MFMediaType_Audio);
        t->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM);
        t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16);
        r->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
        r->SetStreamSelection((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, TRUE);
        HRESULT hr = r->SetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, t);
        t->Release();
        if (SUCCEEDED(hr)) {
          IMFMediaType *cur = 0;
          r->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, &cur);
          job.rate = MFGetAttributeUINT32(cur, MF_MT_AUDIO_SAMPLES_PER_SECOND, 44100);
          job.channels = MFGetAttributeUINT32(cur, MF_MT_AUDIO_NUM_CHANNELS, 2);
          cur->Release();
          for (;;) {
            DWORD flags = 0;
            IMFSample *s = 0;
            if (FAILED(r->ReadSample((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, 0, &flags, 0, &s)) || (flags & MF_SOURCE_READERF_ENDOFSTREAM)) { if (s) s->Release(); break; }
            if (!s) continue;
            IMFMediaBuffer *b = 0;
            s->ConvertToContiguousBuffer(&b);
            BYTE *p; DWORD n;
            b->Lock(&p, 0, &n);
            job.pcm.insert(job.pcm.end(), (Sint16*)p, (Sint16*)(p + n));
            b->Unlock(); b->Release(); s->Release();
          }
          // el mp3 trae silencio del codificador al principio y al final: se recorta para que el bucle no tenga hueco
          if (job.channels >= 1) {
            size_t ch = job.channels, a = 0, b = job.pcm.size() / ch;
            auto quiet = [&](size_t f) { for (size_t c = 0; c < ch; c++) if (abs(job.pcm[f * ch + c]) > 8) return false; return true; };
            while (a < b && quiet(a)) a++;
            while (b > a && quiet(b - 1)) b--;
            job.pcm = std::vector<Sint16>(job.pcm.begin() + a * ch, job.pcm.begin() + b * ch);
          }
          job.ok = job.channels >= 1 && job.channels <= 8 && job.pcm.size() > (size_t)job.channels * 1000;
        }
        r->Release();
      }
      MFShutdown();
      CoUninitialize();
      job.done = true;
    }

    // lo que lee el callback de SDL (su propio hilo)
    struct Playback {
      std::mutex m;
      std::vector<Sint16> pcm;
      size_t pos = 0;
      int channels = 2, rate = 44100;
      bool loop = true, ended = false;
      float gain = 0, target = 0;
    } pb;

    void Callback(void *, Uint8 *stream, int len) {
      std::lock_guard<std::mutex> l(pb.m);
      Sint16 *out = (Sint16*)stream;
      int ch = pb.channels, frames = len / (2 * ch);
      float step = 1.0f / (FADE_S * pb.rate);
      for (int f = 0; f < frames; f++) {
        if (!pb.ended && pb.pos + ch > pb.pcm.size()) { if (pb.loop) pb.pos = 0; else pb.ended = true; }
        pb.gain = pb.gain < pb.target ? std::min(pb.target, pb.gain + step) : std::max(pb.target, pb.gain - step);
        for (int c = 0; c < ch; c++) out[f * ch + c] = pb.ended ? 0 : (Sint16)(pb.pcm[pb.pos + c] * pb.gain);
        if (!pb.ended) pb.pos += ch;
      }
    }

    // el resto lo maneja el hilo del juego (Update) y lo leen las páginas del menú
    std::mutex g;
    std::vector<Track> tracks;
    bool scanned = false;
    SDL_AudioDeviceID dev = 0;
    std::string playing, title, want; // archivo que suena, su título y el que debería sonar
    std::shared_ptr<Job> job;
    Context current = C_None;
    bool restart = false;
    Uint32 lastPoll = 0;
    std::mt19937 rng((unsigned)time(0));

    void Scan() {
      tracks.clear();
      boost::system::error_code ec;
      for (boost::filesystem::directory_iterator it(DIR, ec), end; !ec && it != end; it.increment(ec)) {
        std::string ext = boost::algorithm::to_lower_copy(it->path().extension().string());
        if (ext != ".mp3" && ext != ".wav" && ext != ".wma" && ext != ".m4a" && ext != ".aac" && ext != ".flac") continue;
        Track t;
        t.file = it->path().filename().string();
        t.title = it->path().stem().string();
        boost::algorithm::replace_all(t.title, "_", " ");
        tracks.push_back(t);
      }
      std::sort(tracks.begin(), tracks.end(), [](const Track &a, const Track &b) { return a.file < b.file; });
      scanned = true;
    }

    bool Exists(const std::string &file) {
      for (const Track &t : tracks) if (t.file == file) return true;
      return false;
    }

    std::string RandomTrack(const std::string &avoid) {
      if (tracks.empty()) return "";
      if (tracks.size() == 1) return tracks[0].file;
      std::string f;
      do f = tracks[rng() % tracks.size()].file; while (f == avoid);
      return f;
    }

    float Volume(Context c) {
      if (c == C_None) return 0;
      float master = std::min(1.0f, 2.0f * (float)GetConfiguration()->GetReal("audio_volume", 0.5f)); // 0.5 por defecto = pleno, como la intro
      float v = c == C_Menu ? GetConfiguration()->GetReal("music_volume_menu", 0.7f) : GetConfiguration()->GetReal("music_volume_match", 0.3f);
      return std::max(0.0f, std::min(1.0f, v)) * master;
    }

    void CloseDevice() {
      if (dev) { SDL_CloseAudioDevice(dev); dev = 0; SDL_QuitSubSystem(SDL_INIT_AUDIO); }
      std::lock_guard<std::mutex> l(pb.m);
      pb.pcm.clear(); pb.pcm.shrink_to_fit(); pb.pos = 0; pb.gain = pb.target = 0; pb.ended = false;
      playing.clear(); title.clear();
    }

    void Start(Job &j, bool loop, float volume) {
      if (SDL_InitSubSystem(SDL_INIT_AUDIO) != 0) return;
      {
        std::lock_guard<std::mutex> l(pb.m);
        pb.pcm.swap(j.pcm);
        pb.pos = 0; pb.channels = j.channels; pb.rate = j.rate; pb.loop = loop; pb.ended = false; pb.gain = 0; pb.target = volume;
      }
      SDL_AudioSpec spec = {};
      spec.freq = j.rate; spec.format = AUDIO_S16SYS; spec.channels = (Uint8)j.channels; spec.samples = 2048; spec.callback = Callback;
      dev = SDL_OpenAudioDevice(0, 0, &spec, 0, 0); // sin cambios permitidos: SDL convierte a lo que tenga la placa
      if (!dev) { SDL_QuitSubSystem(SDL_INIT_AUDIO); std::lock_guard<std::mutex> l(pb.m); pb.pcm.clear(); return; }
      playing = j.file;
      for (const Track &t : tracks) if (t.file == j.file) title = t.title;
      SDL_PauseAudioDevice(dev, 0);
      Log(e_Notice, "Music", "Start", "sonando: " + j.file);
    }

  }

  const std::vector<Track> &Tracks(bool rescan) {
    std::lock_guard<std::mutex> l(g);
    if (rescan || !scanned) Scan();
    return tracks;
  }

  std::string Selection(Context context) {
    if (context == C_Menu) return GetConfiguration()->Get("music_menu", "random");
    if (context == C_Match) return GetConfiguration()->Get("music_match", "Creadores - La hinchada.mp3");
    return "off";
  }

  void Update(Context context) {
    std::lock_guard<std::mutex> l(g);
    Uint32 now = SDL_GetTicks();
    if (context == current && !restart && now - lastPoll < 100) return; // 10 veces por segundo alcanza
    lastPoll = now;
    if (!scanned) Scan();

    std::string sel = Selection(context);
    bool random = sel == "random";
    if (context != current || restart) {
      current = context;
      restart = false;
      if (sel == "off" || context == C_None) want.clear();
      else if (random) want = !playing.empty() && Exists(playing) ? playing : RandomTrack(""); // al azar: si ya suena uno, sigue
      else want = Exists(sel) ? sel : "";
    }

    bool ended;
    { std::lock_guard<std::mutex> pl(pb.m); ended = pb.ended; pb.loop = !random || tracks.size() < 2; }
    if (ended && random && want == playing) want = RandomTrack(playing); // terminó: el siguiente

    float volume = Volume(context);
    if (!playing.empty() && want == playing) { std::lock_guard<std::mutex> pl(pb.m); pb.target = volume; return; }

    // hay que cambiar: primero se apaga el que suena
    if (!playing.empty()) {
      std::lock_guard<std::mutex> pl(pb.m);
      pb.target = 0;
      if (pb.gain > 0 && !pb.ended) return;
    }
    if (!playing.empty()) CloseDevice();

    if (job && job->done) {
      std::shared_ptr<Job> j = job;
      job.reset();
      if (j->ok && j->file == want) Start(*j, !random || tracks.size() < 2, volume);
      else if (!j->ok && j->file == want) want.clear(); // no se pudo leer: silencio en vez de reintentar sin fin
    }
    if (!job && playing.empty() && !want.empty()) {
      job = std::make_shared<Job>();
      job->file = want;
      std::shared_ptr<Job> j = job;
      std::thread([j] { Decode(*j); }).detach();
    }
  }

  void Restart() {
    std::lock_guard<std::mutex> l(g);
    restart = true;
  }

  std::string NowPlaying() {
    std::lock_guard<std::mutex> l(g);
    return title;
  }

  void Shutdown() {
    std::lock_guard<std::mutex> l(g);
    CloseDevice();
  }

}
#else
#include "music.hpp"
// shortcut: Android sin Media Foundation: sin música de menú; decodificar mp3 con otra librería si se quiere.
namespace Music {
  const std::vector<Track> &Tracks(bool) { static std::vector<Track> none; return none; }
  std::string Selection(Context) { return ""; }
  void Update(Context) {}
  void Restart() {}
  std::string NowPlaying() { return ""; }
  void Shutdown() {}
}
#endif
