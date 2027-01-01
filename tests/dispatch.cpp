/********************************************************************************
*                                                                               *
*                  Hashed message dispatch must match the map order              *
*                                                                               *
*********************************************************************************
* duz: narrow map entries are dispatched through a hash per metaclass and      *
* wide ranges by search.  This checks that the result is the upstream one:      *
* the first matching entry of the most derived class, before and after         *
* FXApp::init, and from several threads at once.                                *
* Run with a display (e.g. Xvfb); prints OK or FAILED, exit code 0 or 1.        *
********************************************************************************/
#include "fx.h"


// Many narrow keys, enough that removing them shrinks the hash several times
class Base : public FXObject {
  FXDECLARE(Base)
public:
  long onBase(FXObject*,FXSelector,void*){ return 1; }
  long onChanged(FXObject*,FXSelector,void*){ return 2; }
  };

FXDEFMAP(Base) BaseMap[]={
  FXMAPFUNCS(SEL_COMMAND,1,15,Base::onBase),
  FXMAPFUNCS(SEL_COMMAND,16,30,Base::onBase),
  FXMAPFUNCS(SEL_COMMAND,31,45,Base::onBase),
  FXMAPFUNCS(SEL_COMMAND,46,60,Base::onBase),
  FXMAPFUNCS(SEL_COMMAND,61,75,Base::onBase),
  FXMAPFUNCS(SEL_COMMAND,76,90,Base::onBase),
  FXMAPFUNCS(SEL_COMMAND,91,105,Base::onBase),
  FXMAPFUNCS(SEL_COMMAND,106,120,Base::onBase),
  FXMAPFUNCS(SEL_CHANGED,1,10,Base::onChanged),
  };

FXIMPLEMENT(Base,FXObject,BaseMap,ARRAYNUMBER(BaseMap))


// A wide range over all of Base's commands, a narrow key before it and one after
class Derived : public Base {
  FXDECLARE(Derived)
public:
  long onFive(FXObject*,FXSelector,void*){ return 5; }
  long onRange(FXObject*,FXSelector,void*){ return 3; }
  long onSeven(FXObject*,FXSelector,void*){ return 7; }
  };

FXDEFMAP(Derived) DerivedMap[]={
  FXMAPFUNC(SEL_COMMAND,5,Derived::onFive),
  FXMAPFUNCS(SEL_COMMAND,1,1000,Derived::onRange),
  FXMAPFUNC(SEL_COMMAND,7,Derived::onSeven),
  };

FXIMPLEMENT(Derived,Base,DerivedMap,ARRAYNUMBER(DerivedMap))


// Only ever used from the threads, so its first message comes from all of them
class Racer : public Base {
  FXDECLARE(Racer)
  };

FXIMPLEMENT(Racer,Base,nullptr,0)


static int failed=0;

static void check(bool ok,const char* what,int id,long got,long want){
  if(!ok){ fxmessage("FAILED: %s id %d: got %ld, want %ld\n",what,id,got,want); ++failed; }
  }

// What upstream's first-match search returns
static long expectDerived(int id){
  return id==5 ? 5 : 3;
  }

static void dispatch(const char* when){
  Base b; Derived d;
  int before=failed;
  for(int id=1;id<=120;++id){
    check(b.handle(nullptr,FXSEL(SEL_COMMAND,id),nullptr)==1,"base command",id,b.handle(nullptr,FXSEL(SEL_COMMAND,id),nullptr),1);
    long got=d.handle(nullptr,FXSEL(SEL_COMMAND,id),nullptr);
    check(got==expectDerived(id),"derived command",id,got,expectDerived(id));
    }
  for(int id=1;id<=10;++id){
    long got=d.handle(nullptr,FXSEL(SEL_CHANGED,id),nullptr);
    check(got==2,"derived inherits changed",id,got,2);
    }
  long got=d.handle(nullptr,FXSEL(SEL_COMMAND,1001),nullptr);
  check(got==0,"derived beyond range",1001,got,0);
  fxmessage("%s: %s\n",when,failed==before?"ok":"FAILED");
  }


class Sender : public FXThread {
public:
  FXint run(){
    Racer r;
    int bad=0;
    for(int id=1;id<=120;++id) if(r.handle(nullptr,FXSEL(SEL_COMMAND,id),nullptr)!=1) ++bad;
    for(int id=1;id<=10;++id) if(r.handle(nullptr,FXSEL(SEL_CHANGED,id),nullptr)!=2) ++bad;
    return bad;
    }
  };

static void threads(){
  const int n=8;
  Sender s[n];
  for(int i=0;i<n;++i) s[i].start();
  int bad=0;
  for(int i=0;i<n;++i){ FXint code=0; s[i].join(code); bad+=code; }
  if(bad){ fxmessage("FAILED: threads: %d wrong dispatches\n",bad); ++failed; }
  fxmessage("threads: %s\n",bad?"FAILED":"ok");
  }


int main(int argc,char** argv){
  threads();
  dispatch("before FXApp");
  FXApp app("dispatch","FoxTest");
  app.init(argc,argv);
  dispatch("after init");
  fxmessage(failed?"FAILED\n":"OK\n");
  return failed?1:0;
  }
