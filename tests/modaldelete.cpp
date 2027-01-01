/********************************************************************************
*                                                                               *
*                     Window deleted inside its modal loop                       *
*                                                                               *
*********************************************************************************
* duz: a front end crashed in getModalWindow()->raise() on focus-in after the    *
* window a modal loop ran for had been deleted.  Checks for runModalFor() and    *
* runModalWhileShown(): once the window is deleted getModalWindow() no longer    *
* returns it, and the loop ends.                                                 *
* Run with a display (e.g. Xvfb); prints OK or FAILED, exit code 0 or 1.        *
********************************************************************************/
#include "fx.h"


static int failed=0;


class Win : public FXMainWindow {
  FXDECLARE(Win)
protected:
  Win(){}
public:
  enum { ID_KILL=FXMainWindow::ID_LAST, ID_WATCHDOG };
  FXDialogBox* dlg=nullptr;
  FXbool stuck=false;
public:
  Win(FXApp* a):FXMainWindow(a,"modaldelete",nullptr,nullptr,DECOR_ALL,0,0,200,100){}
  long onKill(FXObject*,FXSelector,void*){
    FXWindow* dead=dlg;
    delete dlg;
    dlg=nullptr;
    if(getApp()->getModalWindow()==dead){ fxmessage("FAILED: getModalWindow() returns the deleted window\n"); ++failed; }
    return 1;
    }
  long onWatchdog(FXObject*,FXSelector,void*){
    stuck=true;
    getApp()->stopModal();
    return 1;
    }
  void run(const char* what,FXint (*loop)(FXApp*,FXWindow*)){
    dlg=new FXDialogBox(this,what);
    dlg->create();
    dlg->show(PLACEMENT_OWNER);
    stuck=false;
    getApp()->addTimeout(this,ID_KILL,FXTime(50)*1000000);
    getApp()->addTimeout(this,ID_WATCHDOG,FXTime(2000)*1000000);
    loop(getApp(),dlg);
    getApp()->removeTimeout(this,ID_WATCHDOG);
    fxmessage("%s: loop %s\n",what,stuck?"survived its window":"ended");
    if(stuck) ++failed;
    }
  };

FXDEFMAP(Win) WinMap[]={
  FXMAPFUNC(SEL_TIMEOUT,Win::ID_KILL,Win::onKill),
  FXMAPFUNC(SEL_TIMEOUT,Win::ID_WATCHDOG,Win::onWatchdog),
  };

FXIMPLEMENT(Win,FXMainWindow,WinMap,ARRAYNUMBER(WinMap))


int main(int argc,char** argv){
  FXApp app("modaldelete","FoxTest");
  app.init(argc,argv);
  Win* win=new Win(&app);
  app.create();
  win->show(PLACEMENT_SCREEN);
  win->run("runModalFor",[](FXApp* a,FXWindow* w){ return a->runModalFor(w); });
  win->run("runModalWhileShown",[](FXApp* a,FXWindow* w){ return a->runModalWhileShown(w); });
  fxmessage(failed?"FAILED\n":"OK\n");
  return failed?1:0;
  }
