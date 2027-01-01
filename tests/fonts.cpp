/********************************************************************************
*                                                                               *
*                      Core X11 and Xft fonts side by side                      *
*                                                                               *
********************************************************************************/
/*
  FOX is built with core X11 fonts (no Xft), with Xft fonts, or with both:
  Xft and -DUSE_XLFD.  This test is compiled with the same definitions.
  With both, FXFont::Bitmap picks a core X11 font per font and FXFont::Vector
  an Xft one; fonts naming neither, e.g. those saved before, follow the
  registry entry [SETTINGS] fontdefault, "vector" (default) or "bitmap".  An
  installation coming from bitmap fonts gets fontdefault = bitmap, system wide
  in /etc/xdg/foxrc/fox.rc or per user in ~/.config/fox.rc.

  This checks the build at hand and exits non-zero on failure.  It needs a
  display, and in "both" a second run with fontdefault = bitmap:

      Xvfb :93 -screen 0 800x400x24 -nolisten tcp &
      DISPLAY=:93 fonts [-o fonts.ppm]
      mkdir -p /tmp/fonts/.config
      printf '[SETTINGS]\nfontdefault = bitmap\n' > /tmp/fonts/.config/fox.rc
      DISPLAY=:93 HOME=/tmp/fonts fonts

  After merging an upstream release:

  - Every new or touched Xft/XLFD spot must dispatch on the font, not on the
    build; a clean merge can still bring in the old pattern and compile:

      grep -n "#elif defined(HAVE_XFT_H)\|#ifdef HAVE_XFT_H\|#ifndef HAVE_XFT_H" lib/FX*.cpp

    Known harmless: FXApp.cpp (Xft init, default font), FXDCWindow.cpp (XftDraw
    and its clipping, always present with Xft), FXFont.cpp's commented drawText.
  - Run this test in each of the three builds.
*/
#include "fx.h"
#include <stdio.h>
#include <string.h>


// As xincs.h has it
#if !defined(HAVE_XFT_H) || defined(USE_XLFD)
#define HAVE_XLFD 1
#endif

#if defined(HAVE_XFT_H) && defined(HAVE_XLFD)
static const char mode[]="both";
#elif defined(HAVE_XFT_H)
static const char mode[]="vector";
#else
static const char mode[]="bitmap";
#endif

static int failed=0;

static void check(bool ok,const char* what){
  printf("%s: %s\n",ok?"ok":"FAILED",what);
  if(!ok) failed++;
  }

static bool isBitmap(const FXFont* f){
  return (f->getFlags()&FXFont::Bitmap)!=0;
  }

// What a font asks for: nothing, FXFont::Bitmap, FXFont::Vector, a raw X11 name
enum Kind { Plain, Bitmap, Vector, Raw };

// Whether a font of that kind must come out as a core font, written out per
// build and fontdefault instead of derived as FXFont::wantsBitmap() does it
static bool wantBitmap(Kind k){
  static const bool core[4][4]={
    //  Plain  Bitmap Vector Raw
    {   true,  true,  true,  true  },    // bitmap
    {   false, false, false, false },    // vector
    {   false, true,  false, true  },    // both, fontdefault = vector
    {   true,  true,  false, true  }     // both, fontdefault = bitmap
    };
#if defined(HAVE_XFT_H) && defined(HAVE_XLFD)
  int row=FXString::comparecase(FXApp::instance()->reg().readStringEntry("SETTINGS","fontdefault","vector"),"bitmap")==0 ? 3 : 2;
#elif defined(HAVE_XFT_H)
  int row=1;
#else
  int row=0;
#endif
  return core[row][k];
  }


static FXCheckButton* findCheck(FXWindow* w,const char* text){
  for(FXWindow* c=w->getFirst(); c; c=c->getNext()){
    if(c->isMemberOf(FXMETACLASS(FXCheckButton)) && ((FXCheckButton*)c)->getText()==text) return (FXCheckButton*)c;
    if(FXCheckButton* r=findCheck(c,text)) return r;
    }
  return nullptr;
  }


// Fonts of both kinds, their metrics and drawing them through one DC
static void fonts(FXApp& app,const char* ppm){
  static const struct { const char* spec; Kind kind; } fs[]={
    {"helvetica,120",Plain},
    {"helvetica,120,,,,,16384",Bitmap},         // FXFont::Bitmap
    {"courier,100,bold,,,,16385",Bitmap},       // FXFont::Bitmap|FXFont::Mono
    {"fixed",Raw},
    {"DejaVu Sans Mono,100",Plain},
    {"DejaVu Sans Mono,100,,,,,32768",Vector}   // FXFont::Vector
    };
  const char* specs[ARRAYNUMBER(fs)];
  for(FXuint i=0; i<ARRAYNUMBER(fs); i++) specs[i]=fs[i].spec;
  const FXint n=ARRAYNUMBER(specs);
  const FXint W=640,H=40*n;
  FXFont* font[n];

  for(FXint i=0; i<n; i++){
    font[i]=new FXFont(&app,specs[i]);
    font[i]->create();
    printf("%-28s -> %s '%s' height=%d width=%d\n",specs[i],isBitmap(font[i])?"core":"xft",font[i]->getActualName().text(),font[i]->getFontHeight(),font[i]->getTextWidth("Some Fonts"));
    check(font[i]->id()!=0,FXString::value("%s created",specs[i]).text());
    check(isBitmap(font[i])==wantBitmap(fs[i].kind),FXString::value("%s renderer",specs[i]).text());
    check(0<font[i]->getTextWidth("Some Fonts") && 0<font[i]->getFontAscent(),FXString::value("%s metrics",specs[i]).text());
    }

  // The hint survives the font string, as in the registry
  FXFont rt(&app,font[1]->getFont());
  rt.create();
  check(rt.getFont()==specs[1] && isBitmap(&rt)==isBitmap(font[1]),"font string round trip");

  // One DC switching between both kinds; every line must leave ink
  FXImage* img=new FXImage(&app,nullptr,IMAGE_KEEP|IMAGE_OWNED,W,H);
  img->create();
  FXDCWindow* dc=new FXDCWindow(img);
  dc->setForeground(FXRGB(255,255,255));
  dc->fillRectangle(0,0,W,H);
  dc->setForeground(FXRGB(0,0,0));
  dc->setBackground(FXRGB(255,255,160));
  for(FXint i=0; i<n; i++){
    dc->setFont(font[i]);
    FXint y=40*i+font[i]->getFontAscent()+8;
    dc->drawText(10,y,FXString::value("%s  [%s]",specs[i],isBitmap(font[i])?"core":"xft"));
    dc->drawImageText(440,y,"Image",5);
    }
  delete dc;
  img->restore();
  for(FXint i=0; i<n; i++){
    FXint ink=0,bg=0;
    for(FXint y=40*i; y<40*(i+1); y++){
      for(FXint x=0; x<W; x++){
        FXColor c=img->getPixel(x,y);
        if(c==FXRGB(255,255,160)) bg++;
        else if(FXREDVAL(c)<128) ink++;
        }
      }
    check(ink>50 && bg>0,FXString::value("%s drawn",specs[i]).text());
    }
  if(ppm){
    if(FILE* fp=fopen(ppm,"wb")){
      fprintf(fp,"P6\n%d %d\n255\n",W,H);
      for(FXint i=0; i<W*H; i++){
        FXColor c=img->getData()[i];
        FXuchar rgb[3]={(FXuchar)FXREDVAL(c),(FXuchar)FXGREENVAL(c),(FXuchar)FXBLUEVAL(c)};
        fwrite(rgb,1,3,fp);
        }
      fclose(fp);
      }
    }
  delete img;

  // Switching a created font to the other kind, as an application font change does
  FXFont* sw=font[1];
  FXFontDesc d=sw->getFontDesc();
  d.flags&=~FXFont::Bitmap;
  d.flags|=FXFont::Vector;
  sw->destroy();
  sw->setFontDesc(d);
  sw->create();
  check(sw->id()!=0 && isBitmap(sw)==wantBitmap(Vector),"switched to xft");
  d.flags&=~FXFont::Vector;
  d.flags|=FXFont::Bitmap;
  sw->destroy();
  sw->setFontDesc(d);
  sw->create();
  check(sw->id()!=0 && isBitmap(sw)==wantBitmap(Bitmap),"switched back to core");

  for(FXint i=0; i<n; i++){
    font[i]->destroy();
    delete font[i];
    }
  }


// Listing either kind
static void lists(){
  FXFontDesc* list;
  FXuint num;
  static const struct { FXuint hints; Kind kind; } hintset[]={
    {0,Plain},{FXFont::Bitmap,Bitmap},{FXFont::Vector,Vector}
    };
  for(const auto& h : hintset){
    FXuint hints=h.hints;
    bool ok=FXFont::listFonts(list,num,FXString::null,0,0,0,0,hints);
    FXuint marked=0;
    for(FXuint i=0; ok && i<num; i++){
      if(list[i].flags&FXFont::Bitmap) marked++;
      }
    printf("list for hints %u: %u faces, %u marked bitmap\n",hints,ok?num:0,marked);
    check(ok && 0<num && marked==(wantBitmap(h.kind)?num:0),FXString::value("list for hints %u",hints).text());
    if(ok) freeElms(list);
    }
  }


// The dialog's Bitmap toggle, wired to its selector and flipping the flag
static void dialog(FXApp& app,FXWindow* owner){
  FXFontDialog* dlg=new FXFontDialog(owner,"Font");
  FXFontDesc d;
  d.setFont("helvetica,120,,,,,16384");
  dlg->create();
  dlg->setFontDesc(d);
  FXCheckButton* cb=findCheck(dlg,"Bitmap:");
#if defined(HAVE_XFT_H) && defined(HAVE_XLFD)
  check(cb!=nullptr,"dialog has Bitmap toggle");
  if(cb){
    // A stale FXFontDialog object reads the accept button at the old offset
    check(cb->getSelector()==FXFontSelector::ID_BITMAP && cb->getTarget() && cb->getTarget()->isMemberOf(FXMETACLASS(FXFontSelector)),"toggle wired to the selector");
    cb->handle(cb,FXSEL(SEL_UPDATE,0),nullptr);
    check(cb->getCheck()==true,"toggle shows bitmap font");
    cb->setCheck(false);
    cb->getTarget()->handle(cb,FXSEL(SEL_COMMAND,cb->getSelector()),(void*)(FXuval)false);
    check(!(dlg->getFontDesc().flags&FXFont::Bitmap) && (dlg->getFontDesc().flags&FXFont::Vector),"toggle selects xft explicitly");
    // All Fonts lists raw core font names, so the toggle has no say
    FXCheckButton* all=findCheck(dlg,"All Fonts:");
    check(all!=nullptr,"dialog has All Fonts toggle");
    if(all){
      all->getTarget()->handle(all,FXSEL(SEL_COMMAND,all->getSelector()),(void*)(FXuval)true);
      cb->handle(cb,FXSEL(SEL_UPDATE,0),nullptr);
      check(!cb->isEnabled() && cb->getCheck()==true,"toggle disabled and core with All Fonts");
      all->getTarget()->handle(all,FXSEL(SEL_COMMAND,all->getSelector()),(void*)(FXuval)false);
      cb->handle(cb,FXSEL(SEL_UPDATE,0),nullptr);
      check(cb->isEnabled() && cb->getCheck()==false,"toggle enabled and xft again without All Fonts");
      }
    }
#else
  check(cb==nullptr,"no Bitmap toggle with one renderer");
#endif
  delete dlg;
  }


// Fonts naming neither kind follow [SETTINGS] fontdefault; explicit ones don't
static void defaults(FXApp& app,FXWindow* owner){
#if defined(HAVE_XFT_H) && defined(HAVE_XLFD)
  FXRegistry& reg=app.reg();
  FXString saved=reg.readStringEntry("SETTINGS","fontdefault","");
  FXbool modified=reg.isModified();
  static const char* kinds[]={"vector","bitmap"};
  for(const char* kind : kinds){
    reg.writeStringEntry("SETTINGS","fontdefault",kind);
    bool bitmap=kind[0]=='b';
    static const struct { const char* spec; int want; } cases[]={
      {"helvetica,120",-1},             // Follows the default
      {"helvetica,120,,,,,16384",1},
      {"helvetica,120,,,,,32768",0},
      {"fixed",1}
      };
    for(const auto& c : cases){
      FXFont f(&app,c.spec);
      f.create();
      bool want=c.want<0 ? bitmap : c.want==1;
      check(f.id()!=0 && isBitmap(&f)==want && FXFont::wantsBitmap(f.getHints())==want,FXString::value("fontdefault=%s: %s is %s",kind,c.spec,want?"core":"xft").text());
      FXFont g(&app,f.getActualFontDesc());
      g.create();
      check(g.id()!=0 && isBitmap(&g)==want,FXString::value("fontdefault=%s: copy of %s's actual font is %s",kind,c.spec,want?"core":"xft").text());
      }
    FXFontDialog* dlg=new FXFontDialog(owner,"Font");
    FXFontDesc d;
    d.setFont("helvetica,120");
    dlg->create();
    dlg->setFontDesc(d);
    if(FXCheckButton* cb=findCheck(dlg,"Bitmap:")){
      cb->handle(cb,FXSEL(SEL_UPDATE,0),nullptr);
      check(cb->getCheck()==bitmap,FXString::value("fontdefault=%s: toggle shows the default",kind).text());
      cb->getTarget()->handle(cb,FXSEL(SEL_COMMAND,cb->getSelector()),(void*)(FXuval)!bitmap);
      FXFont f(&app,dlg->getFontDesc());
      f.create();
      check(isBitmap(&f)==!bitmap,FXString::value("fontdefault=%s: toggled font is %s",kind,bitmap?"xft":"core").text());
      }
    delete dlg;
    }
  if(saved.empty()) reg.deleteEntry("SETTINGS","fontdefault");
  else reg.writeStringEntry("SETTINGS","fontdefault",saved.text());
  reg.setModified(modified);
#endif
  }


int main(int argc,char** argv){
  const char* ppm=nullptr;
  for(int i=1; i<argc-1; i++){
    if(strcmp(argv[i],"-o")==0) ppm=argv[i+1];
    }
  FXApp app("fonts","test");
  app.init(argc,argv);
  FXMainWindow* win=new FXMainWindow(&app,"fonts",nullptr,nullptr,DECOR_ALL,0,0,100,100);
  app.create();
  printf("fonts=%s fontdefault=%s\n",mode,app.reg().readStringEntry("SETTINGS","fontdefault","vector"));

  // Without a saved normal font, the default one is of the default kind
  FXFont* nf=app.getNormalFont();
  if(!app.reg().readStringEntry("SETTINGS","normalfont",nullptr)){
    check(isBitmap(nf)==wantBitmap(Plain),FXString::value("normal font %s is %s",nf->getFont().text(),isBitmap(nf)?"core":"xft").text());
    if(wantBitmap(Plain)) check(nf->getFont()=="helvetica,90","bitmap default font as in bitmap builds");
    }

  fonts(app,ppm);
  lists();
  dialog(app,win);
  defaults(app,win);
  printf("%s\n",failed?"FAILED":"OK");
  return failed!=0;
  }
