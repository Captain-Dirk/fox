/********************************************************************************
*                                                                               *
*              A cast down, with and without run-time type information          *
*                                                                               *
*********************************************************************************
* Compiled with -fno-rtti (or -GR-) dynamic_cast goes by the metaclass; this    *
* checks that it says what the language says with type information.  Build it   *
* both ways; it needs no display.  Prints OK or FAILED, exit code 0 or 1.       *
********************************************************************************/
#include "fx.h"
#include <stdio.h>

class Base : public FXObject {
  FXDECLARE(Base)
  };
FXIMPLEMENT(Base,FXObject,nullptr,0)

class Derived : public Base {
  FXDECLARE(Derived)
  };
FXIMPLEMENT(Derived,Base,nullptr,0)

class Other : public FXObject {
  FXDECLARE(Other)
  };
FXIMPLEMENT(Other,FXObject,nullptr,0)

static int failed=0;

static void check(bool ok,const char* what){
  if(!ok){ printf("FAILED: %s\n",what); failed++; }
  }

int main(){
  Base base;
  Derived derived;
  Other other;
  FXObject* b=&base;
  FXObject* d=&derived;
  FXObject* o=&other;
  FXObject* none=nullptr;
  const FXObject* cd=&derived;
#ifdef __cpp_rtti
  printf("with type information\n");
#else
  printf("without type information\n");
#endif
  check(dynamic_cast<Base*>(b)==&base,"base as base");
  check(dynamic_cast<Derived*>(b)==nullptr,"base is no derived");
  check(dynamic_cast<Base*>(d)==&derived,"derived as base");
  check(dynamic_cast<Derived*>(d)==&derived,"derived as derived");
  check(dynamic_cast<Base*>(o)==nullptr,"other is no base");
  check(dynamic_cast<Other*>(o)==&other,"other as other");
  check(dynamic_cast<Base*>(none)==nullptr,"nothing stays nothing");
  check(dynamic_cast<const Derived*>(cd)==&derived,"a const one");
  check(dynamic_cast<FXObject*>(d)==&derived,"up to the root");
  printf(failed?"FAILED\n":"OK\n");
  return failed?1:0;
  }
