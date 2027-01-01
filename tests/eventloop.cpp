/********************************************************************************
*                                                                               *
*                Event loop with poll throttling and update batching             *
*                                                                               *
*********************************************************************************
* duz: a front end runs with setDtPollEvents(17ms) and setNUpdates(13).  Checks: *
* - an event read into Xlib's queue during the update walk is handled at once,   *
*   not after the loop blocked till the next timer;                              *
* - runWhileEvents() handles an event that arrived within the poll interval.     *
* Run with a display (e.g. Xvfb); prints OK or FAILED, exit code 0 or 1.        *
********************************************************************************/
#include "fx.h"
#include <X11/Xlib.h>


static int failed=0;
static Display* other=nullptr;          // Second connection sends the events


class Win : public FXMainWindow {
  FXDECLARE(Win)
protected:
  Win(){}
public:
  enum { ID_ARM=FXMainWindow::ID_LAST, ID_RUNWHILE, ID_WATCHDOG };
  FXbool armed=false;
  FXTime sent=0;
  FXTime painted=0;
public:
  Win(FXApp* a):FXMainWindow(a,"eventloop",nullptr,nullptr,DECOR_ALL,0,0,200,100){}
  void expose(){
    XExposeEvent e={};
    e.type=Expose; e.window=id(); e.x=1; e.y=1; e.width=3; e.height=3;
    XSendEvent(other,id(),False,ExposureMask,(XEvent*)&e);
    XSync(other,False);
    sent=FXThread::time();
    painted=0;
    }
  long onUpdate(FXObject* s,FXSelector sel,void* p){
    if(armed){
      armed=false;
      expose();
      XSync((Display*)getApp()->getDisplay(),False);    // Reads the event into Xlib's queue
      }
    return FXMainWindow::onUpdate(s,sel,p);
    }
  long onPaint(FXObject* s,FXSelector sel,void* p){
    if(sent && !painted) painted=FXThread::time();
    return FXMainWindow::onPaint(s,sel,p);
    }
  long onArm(FXObject*,FXSelector,void*){
    armed=true;
    getApp()->refresh();
    getApp()->addTimeout(this,ID_RUNWHILE,FXTime(500)*1000000);
    return 1;
    }
  long onRunWhile(FXObject*,FXSelector,void*){
    FXTime ms=painted ? (painted-sent)/1000000 : -1;
    fxmessage("event queued during updates: handled after %lld ms\n",(long long)ms);
    if(ms<0 || ms>100){ fxmessage("FAILED: event queued during updates waited for a timer\n"); ++failed; }
    getApp()->runWhileEvents();           // A poll, so the next one falls into the poll interval
    expose();
    getApp()->runWhileEvents();
    fxmessage("runWhileEvents within poll interval: %s\n",painted?"handled":"missed");
    if(!painted){ fxmessage("FAILED: runWhileEvents missed an event\n"); ++failed; }
    getApp()->exit(0);
    return 1;
    }
  long onWatchdog(FXObject*,FXSelector,void*){
    fxmessage("FAILED: watchdog\n"); ++failed;
    getApp()->exit(0);
    return 1;
    }
  };

FXDEFMAP(Win) WinMap[]={
  FXMAPFUNC(SEL_UPDATE,0,Win::onUpdate),
  FXMAPFUNC(SEL_PAINT,0,Win::onPaint),
  FXMAPFUNC(SEL_TIMEOUT,Win::ID_ARM,Win::onArm),
  FXMAPFUNC(SEL_TIMEOUT,Win::ID_RUNWHILE,Win::onRunWhile),
  FXMAPFUNC(SEL_TIMEOUT,Win::ID_WATCHDOG,Win::onWatchdog),
  };

FXIMPLEMENT(Win,FXMainWindow,WinMap,ARRAYNUMBER(WinMap))


int main(int argc,char** argv){
  FXApp app("eventloop","FoxTest");
  app.init(argc,argv);
  app.setDtPollEvents(FXTime(17)*1000000);
  app.setNUpdates(13);
  other=XOpenDisplay(nullptr);
  if(!other){ fxmessage("FAILED: no second display connection\n"); return 1; }
  Win* win=new Win(&app);
  app.create();
  win->show(PLACEMENT_SCREEN);
  app.addTimeout(win,Win::ID_ARM,FXTime(500)*1000000);
  app.addTimeout(win,Win::ID_WATCHDOG,FXTime(5000)*1000000);
  app.run();
  XCloseDisplay(other);
  fxmessage(failed?"FAILED\n":"OK\n");
  return failed?1:0;
  }
