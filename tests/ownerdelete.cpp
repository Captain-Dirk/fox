/********************************************************************************
*                                                                               *
*                   Owner or grab owner deleted before its windows               *
*                                                                               *
*********************************************************************************
* duz: deleting a window left two pointers to it behind:                        *
* - the owner of the top windows and popups it owns, which isOwnerOf() walks    *
*   on every event during a modal loop and ~FXMenuCommand reads;               *
* - the grab owner of a posted popup, which gets ID_UNPOST.                     *
* Checks that both are cleared, and that the posted popup still unposts.        *
* Run with a display (e.g. Xvfb); prints OK or FAILED, exit code 0 or 1.        *
********************************************************************************/
#include "fx.h"


static int failed=0;

static void check(FXbool ok,const char* what){
  fxmessage("%s: %s\n",what,ok?"ok":"FAILED");
  if(!ok) ++failed;
  }


int main(int argc,char** argv){
  FXApp app("ownerdelete","FoxTest");
  app.init(argc,argv);
  FXMainWindow* win=new FXMainWindow(&app,"ownerdelete",nullptr,nullptr,DECOR_ALL,0,0,200,100);
  FXDialogBox* dlg=new FXDialogBox(win,"owner");
  FXDialogBox* sub=new FXDialogBox(dlg,"owned");
  FXMenuPane* pane=new FXMenuPane(dlg);
  new FXMenuCommand(pane,"&Item\tCtl-I");
  FXMenuPane* menu=new FXMenuPane(win);
  new FXMenuCommand(menu,"Entry");
  FXMenuButton* button=new FXMenuButton(win,"Menu",nullptr,menu);
  app.create();
  win->show(PLACEMENT_SCREEN);
  app.runWhileEvents();

  // Grab owner deleted while its popup is posted
  button->handle(button,FXSEL(SEL_COMMAND,FXWindow::ID_POST),nullptr);
  check(menu->shown(),"menu posted");
  FXWindow* dead=button;
  delete button;
  FXbool forgot=menu->getGrabOwner()!=dead;
  check(forgot,"posted menu forgets its grab owner");
  if(forgot){
    menu->handle(menu,FXSEL(SEL_COMMAND,FXWindow::ID_UNPOST),nullptr);
    check(!menu->shown(),"menu unposts without its grab owner");
    }

  // Owner deleted before the windows it owns
  dead=dlg;
  delete dlg;
  check(sub->getOwner()!=dead,"owned dialog forgets its owner");
  check(pane->getOwner()!=dead,"owned popup forgets its owner");
  check(!win->isOwnerOf(sub),"owner chain ends at the deleted owner");
  delete pane;
  delete sub;

  fxmessage(failed?"FAILED\n":"OK\n");
  return failed?1:0;
  }
