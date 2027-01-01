/********************************************************************************
*                                                                               *
*          Edges of an MDI child that stick while it is moved or resized        *
*                                                                               *
*********************************************************************************
* With FXMDIChild::setSnapDistance(8) an edge that comes within 8 pixels of an  *
* edge of the client, or of a child beside it, stays there.  Drags two children *
* around with made-up mouse events and looks where they end.                    *
* Run with a display (e.g. Xvfb); prints OK or FAILED, exit code 0 or 1.        *
********************************************************************************/
#include "fx.h"


static int failed=0;

static void check(FXbool ok,const FXchar* what,const FXMDIChild* c){
  if(!ok){ fxmessage("FAILED: %s: at %d,%d size %dx%d\n",what,c->getX(),c->getY(),c->getWidth(),c->getHeight()); ++failed; }
  }

// Press at a place of the child, move by so much, release
static void drag(FXMDIChild* c,FXint wx,FXint wy,FXint dx,FXint dy,FXuint state=0){
  FXEvent ev;
  ev.win_x=wx;
  ev.win_y=wy;
  ev.root_x=1000+c->getX()+wx;
  ev.root_y=1000+c->getY()+wy;
  ev.click_count=1;
  ev.state=state;
  c->handle(c,FXSEL(SEL_LEFTBUTTONPRESS,0),&ev);
  ev.root_x+=dx;
  ev.root_y+=dy;
  ev.moved=true;
  c->handle(c,FXSEL(SEL_MOTION,0),&ev);
  c->handle(c,FXSEL(SEL_LEFTBUTTONRELEASE,0),&ev);
  }

// By its title, and by the middle of its right edge
static void move(FXMDIChild* c,FXint dx,FXint dy,FXuint state=0){ drag(c,60,10,dx,dy,state); }
static void widen(FXMDIChild* c,FXint dx){ drag(c,c->getWidth()-2,c->getHeight()/2,dx,0); }


int main(int argc,char** argv){
  FXApp app("snap","FoxTest");
  app.init(argc,argv);
  FXMainWindow* main=new FXMainWindow(&app,"snap",nullptr,nullptr,DECOR_ALL,0,0,600,500);
  FXMDIClient* client=new FXMDIClient(main,LAYOUT_FILL_X|LAYOUT_FILL_Y);
  FXMDIChild* a=new FXMDIChild(client,"a",nullptr,nullptr,MDI_TRACKING,100,100,200,150);
  FXMDIChild* b=new FXMDIChild(client,"b",nullptr,nullptr,MDI_TRACKING,350,100,200,150);
  app.create();
  main->show(PLACEMENT_SCREEN);
  app.runWhileEvents();
  if(client->getWidth()!=600 || client->getHeight()!=500){
    fxmessage("FAILED: the client is %dx%d\n",client->getWidth(),client->getHeight());
    return 1;
    }

  // Nothing sticks unless asked for
  a->position(100,100,200,150);
  b->position(350,100,200,150);
  move(a,45,0);
  check(a->getX()==145 && a->getWidth()==200,"without a distance it goes where it is put",a);

  // Its right edge comes within 5 of b's left one
  a->setSnapDistance(8);
  a->position(100,100,200,150);
  move(a,45,0);
  check(a->getX()==150 && a->getY()==100 && a->getWidth()==200,"sticks to the window beside it",a);

  // Pulled on, it comes off
  move(a,20,0);
  check(a->getX()==170,"comes off",a);

  // Not while Control is down
  move(a,-25,0,CONTROLMASK);
  check(a->getX()==145,"goes where it is put while Control is down",a);

  // The client's own edges
  move(a,-140,-95);
  check(a->getX()==0 && a->getY()==0,"sticks to the corner of the client",a);
  a->position(100,100,200,150);
  move(a,0,244);
  check(a->getY()==350 && a->getHeight()==150,"sticks to the lower edge of the client",a);

  // A window that is not beside it has no line for it
  a->position(100,300,200,150);
  move(a,45,0);
  check(a->getX()==145,"passes a window that is not beside it",a);

  // Resized, the edge that is dragged sticks and the other one stays
  a->position(100,100,200,150);
  widen(a,46);
  check(a->getX()==100 && a->getWidth()==250,"its right edge sticks when it is made wider",a);
  widen(a,-30);
  check(a->getX()==100 && a->getWidth()==220,"and comes off",a);

  // The other one does not stick when that is not asked of it
  b->position(350,100,200,150);
  a->position(100,100,200,150);
  move(b,-46,0);
  check(b->getX()==304,"a window without a distance goes where it is put",b);

  fxmessage(failed?"FAILED\n":"OK\n");
  return failed?1:0;
  }
