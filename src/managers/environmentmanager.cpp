// written by bastiaan konings schuiling 2008 - 2014
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "environmentmanager.hpp"

#include <SDL2/SDL.h>
#include <boost/thread.hpp>
#include <cstdio>
#include <cstdlib>
#include <string>
#ifndef _WIN32
#define _popen popen
#define _pclose pclose
#endif

namespace blunted {

  template<> EnvironmentManager* Singleton<EnvironmentManager>::singleton = 0;

  EnvironmentManager::EnvironmentManager() {
    quit.SetData(false);
    startTime = boost::posix_time::microsec_clock::local_time();
    scaleSince = startTime;
    gameSince_ms = 0;
    timeScale = 1.0;
  };

  EnvironmentManager::~EnvironmentManager() {
  };

  unsigned long EnvironmentManager::GetTime_ms() {
    boost::mutex::scoped_lock lock(timeMutex);
    boost::posix_time::ptime now = boost::posix_time::microsec_clock::local_time();
    return (unsigned long)(gameSince_ms + (now - scaleSince).total_microseconds() * 0.001 * timeScale);
  }

  void EnvironmentManager::SetTimeScale(double scale) {
    boost::mutex::scoped_lock lock(timeMutex);
    boost::posix_time::ptime now = boost::posix_time::microsec_clock::local_time();
    gameSince_ms += (now - scaleSince).total_microseconds() * 0.001 * timeScale;
    scaleSince = now;
    timeScale = scale;
  }

  double EnvironmentManager::GetTimeScale() {
    boost::mutex::scoped_lock lock(timeMutex);
    return timeScale;
  }

  void EnvironmentManager::Pause_ms(int duration) {
    boost::this_thread::sleep(boost::posix_time::milliseconds(duration));
  }

  void EnvironmentManager::SignalQuit() {
    quit.SetData(true);
  }

  bool EnvironmentManager::GetQuit() {
    return quit.GetData();
  }

  namespace Recorder {

    boost::mutex mutex;
    FILE *video = 0, *events = 0;
    bool active = false;
    long framesWritten = 0, framesRendered = 0;
    int videoW = 0, videoH = 0;
    // reloj del video: avanza con el del juego dividido por la velocidad (0,25 = cámara lenta 4x, grabada de verdad)
    double baseScale = 0.1, speed = 1.0, videoBase_ms = 0;
    unsigned long gameBase_ms = 0;

    const char *Path() { return getenv("CREADORES_RECORD"); }
    int Fps() { const char *f = getenv("CREADORES_RECORD_FPS"); return f ? std::max(1, atoi(f)) : 60; }

    bool Enabled() { return Path() != 0; }
    bool Active() { return active; }

    double VideoNow() { return videoBase_ms + (EnvironmentManager::GetInstance().GetTime_ms() - gameBase_ms) / speed; }

    void Start() {
      if (!Enabled() || active) return;
      boost::mutex::scoped_lock lock(mutex);
      events = fopen((std::string(Path()) + "_eventos.txt").c_str(), "w");
      const char *scale = getenv("CREADORES_TIMESCALE");
      baseScale = scale ? atof(scale) : 0.1;
      speed = 1.0;
      EnvironmentManager::GetInstance().SetTimeScale(baseScale);
      gameBase_ms = EnvironmentManager::GetInstance().GetTime_ms();
      videoBase_ms = 0;
      framesRendered = 0;
      framesWritten = 0;
      active = true;
    }

    void SetSpeed(double newSpeed) {
      boost::mutex::scoped_lock lock(mutex);
      if (!active || newSpeed == speed) return;
      videoBase_ms = VideoNow();
      gameBase_ms = EnvironmentManager::GetInstance().GetTime_ms();
      speed = newSpeed;
      EnvironmentManager::GetInstance().SetTimeScale(baseScale * speed); // el render tiene el mismo tiempo real por cuadro
    }

    void Stop() {
      boost::mutex::scoped_lock lock(mutex);
      if (!active) return;
      active = false;
      if (events) fprintf(events, "%lu cuadros_render %ld\n%lu cuadros_video %ld\n", (unsigned long)VideoNow(), framesRendered, (unsigned long)VideoNow(), framesWritten);
      if (video) _pclose(video);
      if (events) fclose(events);
      video = events = 0;
      EnvironmentManager::GetInstance().SetTimeScale(1.0);
    }

    unsigned long Time_ms() { boost::mutex::scoped_lock lock(mutex); return active ? (unsigned long)VideoNow() : 0; }

    void Event(const std::string &name, float value) {
      boost::mutex::scoped_lock lock(mutex);
      if (!active || !events) return;
      fprintf(events, "%lu %s %.3f\n", (unsigned long)VideoNow(), name.c_str(), value);
      fflush(events);
    }

    void Frame(int width, int height, const unsigned char *rgba) {
      boost::mutex::scoped_lock lock(mutex);
      if (!active) return;
      if (!video) {
        videoW = width; videoH = height;
        char cmd[1024];
        // el framebuffer viene de abajo hacia arriba: vflip
        snprintf(cmd, sizeof(cmd), "ffmpeg -y -loglevel error -f rawvideo -pix_fmt rgba -s %dx%d -r %d -i - -vf vflip -c:v libx264 -preset ultrafast -crf 14 -pix_fmt yuv420p -movflags +frag_keyframe+empty_moov \"%s.mp4\"",
                 width, height, Fps(), Path());
        video = _popen(cmd, "wb");
        if (!video) { active = false; return; }
      }
      if (width != videoW || height != videoH) return; // no se cambia la resolución en medio de una grabación
      // todos los cuadros de video que ya pasaron (si el render se atrasa, se repite este)
      long due = long(VideoNow() * Fps() / 1000.0) + 1;
      framesRendered++;
      size_t bytes = (size_t)width * height * 4;
      while (framesWritten < due) {
        fwrite(rgba, 1, bytes, video);
        framesWritten++;
      }
    }

  }

}
