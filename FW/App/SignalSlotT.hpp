////////////////////////////////////////////////////////////////////////////////////////
/// A Qt signal-slot like pattern
/// Xi Lin, Sciton
///
//  This file is adoped, under MIT license, from some open source projects, including:
//    jmarrec - nano-signal-slot, MIT
//    froob0 - nod, MIT
//    fritzone - miso
//    Montellese - cpp-signal
//
////The MIT License (MIT)
////Permission is hereby granted, free of charge, to any person obtaining a copy
////of this software and associated documentation files (the "Software"), to deal
////in the Software without restriction, including without limitation the rights
////to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
////copies of the Software, and to permit persons to whom the Software is
////furnished to do so, subject to the following conditions:

////The above copyright notice and this permission notice shall be included in all
////copies or substantial portions of the Software.

////THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
////IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
////FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
////AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
////LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
////OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
////SOFTWARE.

/* ----------- Usage example: ------------------------------------*/

// #include "SignalSlotT.h"
// Signal<2, int> sig;   // decalre a signal with 2 slots, one 'int' argument
// Signal<4, uint16_t, void*> sig2;   // decalre a signal with 4 slots, two arguments
// void func(int n) {}
// FunctionSlot<int> slot(&func);  // a slot using C function
// class A {
//  public:
//    A(): mSlot(this, &A::method) {}  // instanciate slot
//    MemberSlot<A, int> mSlot;        // declare a member slot
//    MemberSlot<A, uint16_t, void*);  // a slot with 2 parameters
//  private:
//    void method(int n) {} //
//    void two_args_function(uint16_t, void*);
//  };
//  sig.Connect(A.mSlot);  // class member method
//  sig.Connect(slot);     // C function
//  sig2.Connect(two_arg_slots);
//  sig.Emit(0);           // invokes both slots

/*------------------------------------------------------------------*/

#pragma once
#include <cstdint>

// Note:
//  1. This implementation is NOT thread safe
//  2. Slots functions always return void, if return is needed, pass a ref or a pointer
//-----------------------------------------------------------------------------------//

typedef enum:
  uint8_t {C_FUNC_SLOT, CPP_MEMBER_SLOT } slot_type_e;

// The abstract Slot interface
template<typename... Arguments> class ISlot
{
public:
  virtual ~ISlot() { }

  // Allows the slot to be called by the signal during firing.
  virtual void operator ()(Arguments... param) const = 0;

  // Allows the slot to be removed via comparison.
  virtual bool operator==(const ISlot<Arguments...> *slot) const = 0;

  slot_type_e SlotType() const
  {
    return m_slotType;
  }

protected:
  slot_type_e m_slotType;

  ISlot(slot_type_e slotType) : m_slotType(slotType) { }

};

////------------- Implementations of C and C++ slots ----------------------------//

// FunctionSlot is for using with C function pointers.
template<typename... Arguments> class FunctionSlot : public ISlot<Arguments...>
{
  typedef void (*FunctPtr)(Arguments...);

public:
  FunctionSlot(FunctPtr funct) : ISlot<Arguments...>(C_FUNC_SLOT), m_pfn(funct) { }

  void operator ()(Arguments... param) const
  {
    return (m_pfn)(param...);
  }

  bool operator==(const ISlot<Arguments...> *slot) const
  {
    if (slot && slot->SlotType() == ISlot<Arguments...>::m_slotType)
    {
      const FunctionSlot<Arguments...> *funct_slot = reinterpret_cast<const FunctionSlot<Arguments...> *>(slot);
      return ((nullptr != funct_slot) && (funct_slot->m_pfn == m_pfn));
    }
    return false;
  }
private:
  FunctPtr m_pfn;

};

// MemberSlot is is for using C++ class member function pointers as slot
template<class ObjectType, typename... Arguments> class MemberSlot : public ISlot<Arguments...>
{
  typedef void (ObjectType::*FunctPtr)(Arguments...);

  ObjectType *_obj;

  FunctPtr _funct;

public:
  MemberSlot(ObjectType *obj, FunctPtr funct) : ISlot<Arguments...>(CPP_MEMBER_SLOT), _obj(obj), _funct(funct) { }

  void operator ()(Arguments... param) const
  {
    return (_obj->*_funct)(param...);
  }

  bool operator==(const ISlot<Arguments...> *slot) const
  {
    if (slot && slot->SlotType() == ISlot<Arguments...>::m_slotType)
    {
      return (slot == this);
    }
    return false;
  }
};


// The Signal class
// This signal only allows 1 slot
template<typename... Arguments> class Signal 
{
public:
  Signal() { }

  virtual ~Signal()
  {
  }

	// connect will auto matically disconnect previous slot
  void Connect(const ISlot<Arguments...>& slot)
  {
    m_slot = (ISlot<Arguments...> *)&slot;
  }

  void Disconnect()
  {
    m_slot = nullptr;
  }

  void Emit(Arguments... param) const
  {
    if (nullptr != m_slot) (*m_slot)(param...);
  }

private:
  ISlot<Arguments...> *m_slot;

};

