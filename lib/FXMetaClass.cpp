/********************************************************************************
*                                                                               *
*                         M e t a C l a s s   O b j e c t                       *
*                                                                               *
*********************************************************************************
* Copyright (C) 1997,2026 by Jeroen van der Zijp.   All Rights Reserved.        *
*********************************************************************************
* This library is free software; you can redistribute it and/or modify          *
* it under the terms of the GNU Lesser General Public License as published by   *
* the Free Software Foundation; either version 3 of the License, or             *
* (at your option) any later version.                                           *
*                                                                               *
* This library is distributed in the hope that it will be useful,               *
* but WITHOUT ANY WARRANTY; without even the implied warranty of                *
* MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the                 *
* GNU Lesser General Public License for more details.                           *
*                                                                               *
* You should have received a copy of the GNU Lesser General Public License      *
* along with this program.  If not, see <http://www.gnu.org/licenses/>          *
********************************************************************************/
#include "xincs.h"
#include "fxver.h"
#include "fxdefs.h"
#include "fxmath.h"
#include "FXElement.h"
#include "FXAtomic.h"
#include "FXRunnable.h"
#include "FXAutoThreadStorageKey.h"
#include "FXThread.h"
#include "FXString.h"
#include "FXMetaClass.h"
#include "FXObject.h"
#include "FXDebugTarget.h"

/*
  Notes:

  - We need a table of all metaclasses, as we should be able to create any type
    of object during deserialization.
  - For MacOS/X support, we moved fxmalloc() and co. here; the reason is that
    when FOX is loaded as a DLL into FXRuby, these symbols need to be resolvable
    in order for the DLL startup code to run properly for the meta class
    initializers; afterward everything's OK.
  - For abstract classes, FXMetaClass contains nullObject() as manufacture function;
    this will always return NULL as abstract classes can't be instantiated.
  - Possibly store hash into FXMetaClass during construction.  Benefits are:
      - No need to recompute it during destruction or growth of hash table.
      - Quick equality test inside getMetaClassFromName().
      - Very minor space penalty.
*/

#define TOPIC_CONSTRUCT 1000

using namespace FX;

namespace FX {

/***********************  Memory Allocation Functions  *************************/

// Allocate memory
FXbool fxmalloc(void** ptr,FXuval size){
  *ptr=nullptr;
  if(size){
    if((*ptr=malloc(size))==nullptr) return false;
    }
  return true;
  }


// Allocate cleaned memory
FXbool fxcalloc(void** ptr,FXuval size){
  *ptr=nullptr;
  if(size){
    if((*ptr=calloc(size,1))==nullptr) return false;
    }
  return true;
  }


// Resize memory
FXbool fxresize(void** ptr,FXuval size){
  void *p=nullptr;
  if(size){
    if((p=realloc(*ptr,size))==nullptr) return false;
    }
  else{
    if(*ptr) free(*ptr);
    }
  *ptr=p;
  return true;
  }


// Allocate and initialize memory
FXbool fxmemdup(void** ptr,const void* src,FXuval size){
  *ptr=nullptr;
  if(src && size){
    if((*ptr=malloc(size))==nullptr) return false;
    memcpy(*ptr,src,size);
    }
  return true;
  }


// String duplicate
FXchar *fxstrdup(const FXchar* str){
  FXchar *ptr=nullptr;
  if(str){
    FXuval size=strlen(str)+1;
    if((ptr=(FXchar*)malloc(size))!=nullptr){
      memcpy(ptr,str,size);
      }
    }
  return ptr;
  }


// Free memory, resets ptr to NULL afterward
void fxfree(void** ptr){
  if(*ptr){
    free(*ptr);
    *ptr=nullptr;
    }
  }


/*************************  FXMetaClass Implementation  ************************/

// Empty but previously used hash table slot
#define EMPTY   ((const FXMetaClass*)-1L)


// Hash table of metaclasses initialized at load-time
const FXMetaClass** FXMetaClass::metaClassTable=nullptr;
FXuint              FXMetaClass::metaClassSlots=0;
FXuint              FXMetaClass::metaClassCount=0;


// Resize global hash table
void FXMetaClass::resize(FXuint slots){
  const FXMetaClass **table;
  const FXMetaClass *ptr;
  FXuint p,x,s;
  callocElms(table,slots);
  for(s=0; s<metaClassSlots; ++s){
    if((ptr=metaClassTable[s])!=nullptr && ptr!=EMPTY){
      p=FXString::hash(ptr->className);
      x=(p<<1)|1;
      while(table[p=(p+x)&(slots-1)]){
        }
      FXASSERT(p<slots);
      table[p]=ptr;
      }
    }
  freeElms(metaClassTable);
  metaClassTable=table;
  metaClassSlots=slots;
  }

#define HASH_RNG 15 // Ranges up to this width are filled into the hash.

// Constructor adds metaclass to the table
FXMetaClass::FXMetaClass(const FXchar* name,FXObject *(fac)(),caller_t cll,const FXMetaClass* base,const void* ass,FXuint nass,FXuint assz):
  className(name),manufacture(fac),baseClass(base),assoc(ass),nassocs(nass),assocsz(assz),callable(0),ranges(0),nranges(0),hashed(0){
  FXTRACE(TOPIC_CONSTRUCT,"FXMetaClass::FXMetaClass(%s)\n",className);
  FXuint p=FXString::hash(className);
  FXuint x=(p<<1)|1;
  if((++metaClassCount<<1) > metaClassSlots){
    resize(metaClassSlots?metaClassSlots<<1:1);
    }
  FXASSERT(metaClassSlots>=metaClassCount);
  while(metaClassTable[p=(p+x)&(metaClassSlots-1)]){
    }
  FXASSERT(p<metaClassSlots);
  metaClassTable[p]=this;

  if(nassocs==0)
    return;
  // Set up list of callables.
  callable = new callable_t[nassocs];
  for (FXuint i=0;i<nassocs;++i){
    const FXObject::FXMapEntry* me=reinterpret_cast<const FXObject::FXMapEntry*>(static_cast<const char*>(assoc) + i*assocsz);
    callable[i].caller=cll;
    callable[i].ppmeth=&me->func;
    if(me->keyhi-me->keylo > HASH_RNG) ++nranges;
    }
  // Index non hashed associations.
  if (nranges){
    ranges=new FXuint[nranges];
    for (FXuint i=0,r=0;i<nassocs;++i){
      const FXObject::FXMapEntry* me=reinterpret_cast<const FXObject::FXMapEntry*>(static_cast<const char*>(assoc) + i*assocsz);
      if(me->keyhi-me->keylo > HASH_RNG) ranges[r++]=i;
      }
    }
  }

void FXMetaClass::hashAssocs(FXHash& h)const{
  if(baseClass) baseClass->hashAssocs(h);
  for (FXint i=nassocs;--i>=0;){
    const FXObject::FXMapEntry* me=reinterpret_cast<const FXObject::FXMapEntry*>(static_cast<const char*>(assoc) + i*assocsz);
    if(me->keyhi-me->keylo > HASH_RNG){
      // Remove from hash what is shadowed by this range; restart when erase shrinks the table.
      for (FXival p=0;p<h.no();++p)
	if (!h.empty(p)){
	  FXSelector key=reinterpret_cast<FXival>(h.key(p));
	  if (me->keylo<=key && key<=me->keyhi){
	    FXival n=h.no();
	    h.erase(p);
	    if (h.no()!=n) p=-1;
	    }
	  }
      }
    else
      for(FXuval key=me->keylo;key<=me->keyhi;++key) if (key) h.insert((FXptr*)key,&callable[i]);
    }
  }

// Acquire load of the hash state, so who reads 2 sees the filled hash.
static inline FXint hashState(const volatile FXint* ptr){
#if defined(_WIN32) && (_MSC_VER >= 1500)
  FXint v=*ptr; _ReadWriteBarrier(); return v;
#elif defined(__GNUC__) && defined(__ATOMIC_ACQUIRE)
  return __atomic_load_n(ptr,__ATOMIC_ACQUIRE);
#else
  FXint v=*ptr; atomicThreadFence(); return v;
#endif
  }

// Fill the hash on the first message, by then the base classes' metaclasses are constructed.
void FXMetaClass::hashOnce() const {
  FXMetaClass* self=const_cast<FXMetaClass*>(this);
  if (atomicBoolCas(&self->hashed,0,1)){
    hashAssocs(self->hash);
    atomicSet(&self->hashed,2);
    }
  else
    while (hashState(&self->hashed)!=2) FXThread::yield();
  }

inline long FXMetaClass::handleRange(FXObject* tgt, FXObject* obj, FXSelector key, void* ptr) const {
  for (FXuint r=0;r<nranges;++r){
    FXuint i=ranges[r];
    const FXObject::FXMapEntry* me=reinterpret_cast<const FXObject::FXMapEntry*>(static_cast<const char*>(assoc) + i*assocsz);
    if (me->keylo<=key && key<=me->keyhi) return callable[i](tgt,obj,key,ptr);
    }
  return baseClass ? baseClass->handleRange(tgt,obj,key,ptr) : tgt->onDefault(obj,key,ptr);
  }

long FXMetaClass::handle (FXObject* tgt, FXObject* obj, FXSelector key, void* ptr) const {
  if (__unlikely(hashState(&hashed)!=2)) hashOnce();
  FXival i=hash.find((void*)(size_t)key);
  if(i>=0)
    return (*static_cast<callable_t*>(hash.data(i)))(tgt,obj,key,ptr);
  else
    return handleRange(tgt,obj,key,ptr);
  }


// Test if subclass
FXbool FXMetaClass::isSubClassOf(const FXMetaClass* metaclass) const {
  const FXMetaClass* cls;
  for(cls=this; cls; cls=cls->baseClass){
    if(cls==metaclass) return true;
    }
  return false;
  }


// Find the FXMetaClass belonging to class name
const FXMetaClass* FXMetaClass::getMetaClassFromName(const FXchar* name){
  if(name && name[0] && metaClassSlots){
    FXuint p=FXString::hash(name);
    FXuint x=(p<<1)|1;
    while(metaClassTable[p=(p+x)&(metaClassSlots-1)]){
      if(metaClassTable[p]!=EMPTY && FXString::compare(metaClassTable[p]->className,name)==0){
        return metaClassTable[p];
        }
      }
    }
  return nullptr;
  }


// Find the FXMetaClass belonging to class name
const FXMetaClass* FXMetaClass::getMetaClassFromName(const FXString& name){
  return getMetaClassFromName(name.text());
  }


// Make instance of class name, a subclass of a given base class
FXObject* FXMetaClass::makeInstanceOfName(const FXchar* name){
  const FXMetaClass *metaclass=getMetaClassFromName(name);
  if(metaclass){
    return metaclass->makeInstance();
    }
  return nullptr;
  }


// Make instance of class name, a subclass of a given base class
FXObject* FXMetaClass::makeInstanceOfName(const FXString& name){
  return makeInstanceOfName(name.text());
  }


// Create an object instance
FXObject* FXMetaClass::makeInstance() const {
  return (*manufacture)();
  }


// Make NULL object; used for abstract classes that may not be instantiated
FXObject* FXMetaClass::nullObject(){
  return nullptr;
  }


// Destructor removes metaclass from the table
FXMetaClass::~FXMetaClass(){
  FXTRACE(TOPIC_CONSTRUCT,"FXMetaClass::~FXMetaClass(%s)\n",className);
  FXuint p=FXString::hash(className);
  FXuint x=(p<<1)|1;
  while(metaClassTable[p=(p+x)&(metaClassSlots-1)]!=this){
    if(!metaClassTable[p]) return;
    }
  metaClassTable[p]=EMPTY;
  if((--metaClassCount<<1) <= metaClassSlots){
    resize(metaClassSlots>>1);
    }
  FXASSERT(metaClassSlots>=metaClassCount);
  delete[] callable;
  delete[] ranges;
  }


void FXMetaClass::dumpMessageMap(const FXMetaClass* m){
  fxmessage("FXMetaClass:%s:%s\n",m->className,m->baseClass?m->baseClass->className:"");
  FXuint i=0;
  do{
    const FXObject::FXMapEntry* map=(const FXObject::FXMapEntry*)m->assoc;
    FXuint inc=m->assocsz;
    FXuint n=m->nassocs;
    while(n--){
      fxmessage("%4u:   %30s:%-5u...%30s:%-5u\n",i,FXDebugTarget::messageTypeName[FXSELTYPE(map->keylo)],FXSELID(map->keylo),FXDebugTarget::messageTypeName[FXSELTYPE(map->keyhi)],FXSELID(map->keyhi));
      map=(const FXObject::FXMapEntry*) (((const FXchar*)map)+inc);
      i++;
      }
    m=m->baseClass;
    fxmessage("\n");
    }
  while(m);
  fxmessage("\n");
  }


void FXMetaClass::dumpMetaClasses(){
  for(FXuint m=0; m<metaClassCount; ++m){
    if(metaClassTable[m]==nullptr || metaClassTable[m]==EMPTY) continue;
    dumpMessageMap(metaClassTable[m]);
    }
  }

}
