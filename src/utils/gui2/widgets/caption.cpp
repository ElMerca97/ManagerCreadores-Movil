// written by bastiaan konings schuiling 2008 - 2014
// this work is public domain. the code is undocumented, scruffy, untested, and should generally not be used for anything important.
// i do not offer support, so don't ask. to be used for inspiration :)

#include "caption.hpp"

#include "../windowmanager.hpp"

#include "SDL2/SDL2_rotozoom.h"

#include <boost/thread/mutex.hpp>

#include <algorithm>

namespace blunted {

  // SDL_ttf/FreeType no son seguros entre hilos: Match::Put (hilo gráfico) y Match::Process/menús (hilo de juego)
  // escriben textos a la vez; sin esto TTF_SizeUTF8 fallaba y el aviso "Córner N de 5" tiraba el juego
  boost::mutex textMutex;

  Gui2Caption::Gui2Caption(Gui2WindowManager *windowManager, const std::string &name, float x_percent, float y_percent, float width_percent, float height_percent, const std::string &caption) : Gui2View(windowManager, name, x_percent, y_percent, width_percent, height_percent) {
    renderedTextHeightPix = 0;
    transparency = 0.0f;

    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
    image = windowManager->CreateImage2D(name, w, h, true);

    color = windowManager->GetStyle()->GetColor(e_DecorationType_Bright1);
    outlineColor = windowManager->GetStyle()->GetColor(e_DecorationType_Dark1);

    SetCaption(caption);
  }

  Gui2Caption::~Gui2Caption() {
  }

  void Gui2Caption::GetImages(std::vector < boost::intrusive_ptr<Image2D> > &target) {
    target.push_back(image);
    Gui2View::GetImages(target);
  }

  void Gui2Caption::SetColor(const Vector3 &color) {
    if (color != this->color) {
      this->color = color;
      Redraw();
    }
  }

  void Gui2Caption::SetOutlineColor(const Vector3 &outlineColor) {
    if (outlineColor != this->outlineColor) {
      this->outlineColor = outlineColor;
      Redraw();
    }
  }

  void Gui2Caption::SetTransparency(float transparency) {
    if (transparency != this->transparency) {
      this->transparency = transparency;
      Redraw();
    }
  }

  void Gui2Caption::Redraw() {
    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);
    int x_margin = 0;
    int y_margin = 0;
    Vector3 textColor = color;
    SDL_Color textColorSDL = { Uint8(textColor.coords[0]), Uint8(textColor.coords[1]), Uint8(textColor.coords[2]) };
    Vector3 textOutlineColor = outlineColor;
    SDL_Color textOutlineColorSDL = { Uint8(textOutlineColor.coords[0]), Uint8(textOutlineColor.coords[1]), Uint8(textOutlineColor.coords[2]) };

    textMutex.lock();
    int outlineWidth = TTF_GetFontOutline(windowManager->GetStyle()->GetFont(e_TextType_DefaultOutline));
    SDL_Surface *textSurfTmp = TTF_RenderUTF8_Blended(windowManager->GetStyle()->GetFont(e_TextType_Caption), caption.c_str(), textColorSDL);
    SDL_Surface *textOutlineSurfTmp = TTF_RenderUTF8_Blended(windowManager->GetStyle()->GetFont(e_TextType_DefaultOutline), caption.c_str(), textOutlineColorSDL);

    int resW = 0, resH = 0;
    TTF_SizeUTF8(windowManager->GetStyle()->GetFont(e_TextType_DefaultOutline), caption.c_str(), &resW, &resH);
    // la escala sale de la altura normal de la letra: las mayúsculas con tilde (Ú, Í, Ñ) agrandan la superficie
    // y achicaban todo el texto (PEÑAROL más chico que NACIONAL); ahora sólo ocupan un poco más arriba
    int refW = 0, refH = 0;
    TTF_SizeUTF8(windowManager->GetStyle()->GetFont(e_TextType_DefaultOutline), "A", &refW, &refH);
    textMutex.unlock();

    float zoomy;
    renderedTextHeightPix = (float)std::max(1, std::min(refH, textOutlineSurfTmp->h));
    zoomy = (float)(h - y_margin * 2) / renderedTextHeightPix;
    int fitOffsetY = 0;
    if (maxWidth_percent > 0) {
      int mx, my, mw, mh;
      windowManager->GetCoordinates(0, 0, maxWidth_percent, 1, mx, my, mw, mh);
      if (resW * zoomy > mw && resW > 0) { // no entra: más chico y centrado en la altura
        zoomy = std::max(0.05f, (float)mw / resW);
        fitOffsetY = std::max(0, int((h - renderedTextHeightPix * zoomy) * 0.5f));
      }
    }
    SDL_Surface *textOutlineSurf = zoomSurface(textOutlineSurfTmp, zoomy, zoomy, 1);
    SDL_Surface *textSurf = zoomSurface(textSurfTmp, zoomy, zoomy, 1);
    SDL_FreeSurface(textOutlineSurfTmp);
    SDL_FreeSurface(textSurfTmp);

    textWidth_percent = windowManager->GetWidthPercent(resW * zoomy);

    image->DrawRectangle(0, 0, w, h, Vector3(0, 0, 0), 0);

    if (resW * zoomy > int(image->GetSize().coords[0]) || resH * zoomy > int(image->GetSize().coords[1])) { // todo: also when smaller, maybe?
      image->Resize(resW * zoomy, resH * zoomy);
      //printf("RESIZING\n");
      width_percent = windowManager->GetWidthPercent(resW * zoomy);
      // height_percent no se toca: la escala sale de él, y si crecía con cada nombre con tilde el texto se agrandaba sin fin hasta tirar el juego
    }

    boost::intrusive_ptr < Resource<Surface> > surfaceRes = image->GetImage();
    surfaceRes->resourceMutex.lock();
    SDL_Surface *surface = surfaceRes->GetResource()->GetData();

    Uint32 color32 = SDL_MapRGBA(surface->format, 0, 0, 0, 0);
    sdl_rectangle_filled(surface, 0, 0, surface->w, surface->h, color32);
    //printf("%i %i - %i %i - %i %i\n", surface->w, surface->h, textOutlineSurf->w, textOutlineSurf->h, textSurf->w, textSurf->h);

    SDL_Rect dstRect;
    dstRect.x = 0;
    dstRect.y = fitOffsetY;
    dstRect.w = 10000;
    dstRect.h = 10000;
    SDL_BlitSurface(textOutlineSurf, NULL, surface, &dstRect);
    dstRect.x = round(outlineWidth * zoomy);
    dstRect.y = fitOffsetY + round(outlineWidth * zoomy);
    SDL_BlitSurface(textSurf, NULL, surface, &dstRect);
    if (transparency > 0.0f) {
      sdl_setsurfacealpha(surface, (1.0f - transparency) * 255);
    }
    surfaceRes->resourceMutex.unlock();

    SDL_FreeSurface(textOutlineSurf);
    SDL_FreeSurface(textSurf);

    image->OnChange();
  }

  void Gui2Caption::SetCaption(const std::string &newCaption) {

    std::string adaptedCaption = newCaption;
    if (adaptedCaption.compare("") == 0) adaptedCaption = " ";
    if (caption.compare(adaptedCaption) != 0) {
      caption = adaptedCaption;
      // mayúsculas también para las letras con tilde/ñ en UTF-8 (á = C3 A1 -> Á = C3 81); toupper solo sabe de ASCII
      for (size_t i = 0; i < caption.size(); i++) {
        unsigned char c = caption[i];
        if (c < 0x80) caption[i] = (char)toupper(c);
        else if (c == 0xC3 && i + 1 < caption.size() && (unsigned char)caption[i + 1] >= 0xA0 && (unsigned char)caption[i + 1] <= 0xBE && (unsigned char)caption[i + 1] != 0xB7) caption[++i] -= 0x20;
      }
      Redraw();
    }
  }

  float Gui2Caption::GetTextWidthPercent(int subStrLength) {
    int x, y, w, h;
    windowManager->GetCoordinates(x_percent, y_percent, width_percent, height_percent, x, y, w, h);

    int resW = 0, resH = 0;
    textMutex.lock();
    TTF_SizeUTF8(windowManager->GetStyle()->GetFont(e_TextType_DefaultOutline), caption.substr(0, subStrLength).c_str(), &resW, &resH);
    textMutex.unlock();

    float zoomy;
    zoomy = (float)h / (float)renderedTextHeightPix;

    return windowManager->GetWidthPercent(resW * zoomy);
  }

}
