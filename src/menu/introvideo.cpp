#ifndef __ANDROID__
#include "introvideo.hpp"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <mfapi.h>
#include <mfidl.h>
#include <mfreadwrite.h>

#include <algorithm>
#include <atomic>
#include <cstring>
#include <mutex>
#include <thread>
#include <vector>

#include "../main.hpp"

#pragma comment(lib, "mfplat.lib")
#pragma comment(lib, "mfreadwrite.lib")
#pragma comment(lib, "mfuuid.lib")
#pragma comment(lib, "ole32.lib")

struct IntroVideo::Impl {
  bool mf = false;
  IMFSourceReader *video = 0;
  int ox = 0, oy = 0, w = 0, h = 0, fh = 0;
  LONG stride = 0;
  SDL_Surface *frame = 0; // cuadro a tamaño original (BGRX de Media Foundation)
  SDL_AudioDeviceID dev = 0;

  std::thread worker;
  std::atomic<bool> quit{false}, started{false}, done{false};
  std::atomic<Uint32> start{0};

  // intercambio con el hilo del menú: el hilo escala en back y lo pasa a ready
  std::mutex m;
  int tw = 0, th = 0; Uint32 tformat = 0; // tamaño y formato que pide el menú
  SDL_Surface *ready = 0;
  bool fresh = false;

  void Run();
  void Render(IMFSample *sample, SDL_Surface *&back);
};

static IMFSourceReader *OpenReader(const std::wstring &url, bool videoProcessing, GUID stream) {
  IMFAttributes *attr = 0;
  if (FAILED(MFCreateAttributes(&attr, 1))) return 0;
  if (videoProcessing) attr->SetUINT32(MF_SOURCE_READER_ENABLE_ADVANCED_VIDEO_PROCESSING, TRUE);
  IMFSourceReader *r = 0;
  HRESULT hr = MFCreateSourceReaderFromURL(url.c_str(), attr, &r);
  attr->Release();
  if (FAILED(hr)) return 0;
  DWORD idx = stream == MFMediaType_Video ? (DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM : (DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM;
  IMFMediaType *t = 0;
  MFCreateMediaType(&t);
  t->SetGUID(MF_MT_MAJOR_TYPE, stream);
  if (stream == MFMediaType_Video) t->SetGUID(MF_MT_SUBTYPE, MFVideoFormat_RGB32);
  else { t->SetGUID(MF_MT_SUBTYPE, MFAudioFormat_PCM); t->SetUINT32(MF_MT_AUDIO_BITS_PER_SAMPLE, 16); }
  r->SetStreamSelection((DWORD)MF_SOURCE_READER_ALL_STREAMS, FALSE);
  r->SetStreamSelection(idx, TRUE);
  hr = r->SetCurrentMediaType(idx, 0, t);
  t->Release();
  if (FAILED(hr)) { r->Release(); return 0; }
  return r;
}

IntroVideo::IntroVideo(const std::string &path) : d(new Impl) {
  CoInitializeEx(0, COINIT_MULTITHREADED); // si el hilo ya tenía COM, da igual
  if (FAILED(MFStartup(MF_VERSION))) return;
  d->mf = true;

  wchar_t full[MAX_PATH];
  std::wstring rel(path.begin(), path.end());
  GetFullPathNameW(rel.c_str(), MAX_PATH, full, 0);

  d->video = OpenReader(full, true, MFMediaType_Video);
  if (!d->video) return;
  IMFMediaType *cur = 0;
  d->video->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, &cur);
  UINT32 fw = 0, fh = 0;
  MFGetAttributeSize(cur, MF_MT_FRAME_SIZE, &fw, &fh);
  d->stride = (LONG)MFGetAttributeUINT32(cur, MF_MT_DEFAULT_STRIDE, fw * 4);
  d->w = fw; d->h = fh; d->fh = fh;
  MFVideoArea area;
  if (SUCCEEDED(cur->GetBlob(MF_MT_MINIMUM_DISPLAY_APERTURE, (UINT8*)&area, sizeof(area), 0))) {
    d->ox = area.OffsetX.value; d->oy = area.OffsetY.value; d->w = area.Area.cx; d->h = area.Area.cy;
  }
  cur->Release();
  d->frame = SDL_CreateRGBSurfaceWithFormat(0, d->w, d->h, 32, SDL_PIXELFORMAT_RGB888);
  if (!d->frame) return;

  // audio: se decodifica entero de una (unos 17 MB) y se encola en SDL
  IMFSourceReader *a = OpenReader(full, false, MFMediaType_Audio);
  if (a) {
    a->GetCurrentMediaType((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, &cur);
    UINT32 rate = MFGetAttributeUINT32(cur, MF_MT_AUDIO_SAMPLES_PER_SECOND, 48000);
    UINT32 channels = MFGetAttributeUINT32(cur, MF_MT_AUDIO_NUM_CHANNELS, 2);
    cur->Release();
    std::vector<Sint16> pcm;
    for (;;) {
      DWORD flags = 0;
      IMFSample *s = 0;
      if (FAILED(a->ReadSample((DWORD)MF_SOURCE_READER_FIRST_AUDIO_STREAM, 0, 0, &flags, 0, &s)) || (flags & MF_SOURCE_READERF_ENDOFSTREAM)) { if (s) s->Release(); break; }
      if (!s) continue;
      IMFMediaBuffer *b = 0;
      s->ConvertToContiguousBuffer(&b);
      BYTE *p; DWORD n;
      b->Lock(&p, 0, &n);
      pcm.insert(pcm.end(), (Sint16*)p, (Sint16*)(p + n));
      b->Unlock(); b->Release(); s->Release();
    }
    a->Release();

    // mismo volumen que el resto del juego: 0.5 (por defecto) = volumen original
    float gain = std::min(1.0f, 2.0f * GetConfiguration()->GetReal("audio_volume", 0.5f));
    for (Sint16 &v : pcm) v = (Sint16)(v * gain);

    if (SDL_InitSubSystem(SDL_INIT_AUDIO) == 0) {
      SDL_AudioSpec want = {};
      want.freq = rate; want.format = AUDIO_S16SYS; want.channels = (Uint8)channels; want.samples = 1024;
      d->dev = SDL_OpenAudioDevice(0, 0, &want, 0, 0);
      if (d->dev) SDL_QueueAudio(d->dev, pcm.data(), (Uint32)(pcm.size() * sizeof(Sint16)));
      else SDL_QuitSubSystem(SDL_INIT_AUDIO);
    }
  }

  d->worker = std::thread([this] { d->Run(); });
}

IntroVideo::~IntroVideo() {
  d->quit = true;
  if (d->worker.joinable()) d->worker.join();
  if (d->dev) { SDL_CloseAudioDevice(d->dev); SDL_QuitSubSystem(SDL_INIT_AUDIO); }
  if (d->video) d->video->Release();
  if (d->frame) SDL_FreeSurface(d->frame);
  if (d->ready) SDL_FreeSurface(d->ready);
  if (d->mf) MFShutdown();
  delete d;
}

bool IntroVideo::Ok() const { return d->video && d->frame; }
bool IntroVideo::Done() const { return d->done; }

void IntroVideo::Impl::Run() {
  CoInitializeEx(0, COINIT_MULTITHREADED);
  SDL_Surface *back = 0;
  IMFSample *pending = 0;
  LONGLONG pendingTs = 0;
  bool eof = false;
  while (!quit) {
    if (!started) { SDL_Delay(2); continue; }
    LONGLONG now = (LONGLONG)(SDL_GetTicks() - start) * 10000; // a unidades de 100 ns

    // el último cuadro cuyo tiempo ya pasó; si vamos atrasados, los anteriores solo se decodifican
    IMFSample *show = 0;
    while (!eof) {
      if (!pending) {
        DWORD flags = 0;
        if (FAILED(video->ReadSample((DWORD)MF_SOURCE_READER_FIRST_VIDEO_STREAM, 0, 0, &flags, &pendingTs, &pending)) || (flags & MF_SOURCE_READERF_ENDOFSTREAM)) { eof = true; break; }
        if (!pending) continue;
      }
      if (pendingTs > now) break;
      if (show) show->Release();
      show = pending;
      pending = 0;
    }
    if (show) { Render(show, back); show->Release(); }
    else if (eof) break;
    else SDL_Delay(2);
  }
  if (pending) pending->Release();
  if (back) SDL_FreeSurface(back);
  done = true;
  CoUninitialize();
}

void IntroVideo::Impl::Render(IMFSample *sample, SDL_Surface *&back) {
  IMFMediaBuffer *b = 0;
  sample->ConvertToContiguousBuffer(&b);
  BYTE *scan0 = 0; LONG pitch = 0;
  IMF2DBuffer *b2 = 0;
  BYTE *raw = 0; DWORD n = 0;
  if (SUCCEEDED(b->QueryInterface(IID_PPV_ARGS(&b2)))) b2->Lock2D(&scan0, &pitch);
  else {
    b->Lock(&raw, 0, &n);
    pitch = stride;
    scan0 = pitch < 0 ? raw + (LONGLONG)(fh - 1) * -pitch : raw; // de abajo hacia arriba
  }
  for (int y = 0; y < h; y++)
    memcpy((Uint8*)frame->pixels + y * frame->pitch, scan0 + (LONGLONG)(y + oy) * pitch + ox * 4, w * 4);
  if (b2) { b2->Unlock2D(); b2->Release(); } else b->Unlock();
  b->Release();

  int dw, dh; Uint32 dformat;
  { std::lock_guard<std::mutex> lock(m); dw = tw; dh = th; dformat = tformat; }
  if (!dw || !dh) return;
  if (back && (back->w != dw || back->h != dh || back->format->format != dformat)) { SDL_FreeSurface(back); back = 0; }
  if (!back) back = SDL_CreateRGBSurfaceWithFormat(0, dw, dh, 32, dformat);
  if (!back) return;

  // escalado bilineal: pide el mismo formato de 32 bits en origen y destino
  SDL_Surface *src = frame->format->format == dformat ? frame : SDL_ConvertSurfaceFormat(frame, dformat, 0);
  if (!src) return;
  SDL_FillRect(back, 0, SDL_MapRGBA(back->format, 0, 0, 0, 255));
  float s = std::min((float)dw / w, (float)dh / h); // entra entero, con bandas si la pantalla no es 16:9
  SDL_Rect rect;
  rect.w = int(w * s); rect.h = int(h * s);
  rect.x = (dw - rect.w) / 2; rect.y = (dh - rect.h) / 2;
  if (SDL_SoftStretchLinear(src, 0, back, &rect) != 0) SDL_BlitScaled(src, 0, back, &rect);
  if (src != frame) SDL_FreeSurface(src);

  std::lock_guard<std::mutex> lock(m);
  std::swap(back, ready);
  fresh = true;
}

bool IntroVideo::CopyTo(SDL_Surface *dst) {
  if (!d->started) {
    d->start = SDL_GetTicks();
    d->started = true;
    if (d->dev) SDL_PauseAudioDevice(d->dev, 0);
  }
  std::lock_guard<std::mutex> lock(d->m);
  d->tw = dst->w; d->th = dst->h; d->tformat = dst->format->format;
  if (!d->fresh || !d->ready || d->ready->w != dst->w || d->ready->h != dst->h || d->ready->format->format != dst->format->format) return false;
  for (int y = 0; y < dst->h; y++)
    memcpy((Uint8*)dst->pixels + y * dst->pitch, (Uint8*)d->ready->pixels + y * d->ready->pitch, dst->w * 4);
  d->fresh = false;
  return true;
}
#else
#include "introvideo.hpp"
// Android: sin Media Foundation no hay video de intro; Ok() falso hace que el juego la saltee.
struct IntroVideo::Impl {};
IntroVideo::IntroVideo(const std::string &) : d(0) {}
IntroVideo::~IntroVideo() {}
bool IntroVideo::Ok() const { return false; }
bool IntroVideo::CopyTo(SDL_Surface *) { return false; }
bool IntroVideo::Done() const { return true; }
#endif
