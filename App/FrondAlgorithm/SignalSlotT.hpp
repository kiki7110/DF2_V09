
#pragma once
#include <cstdint>

typedef enum: uint8_t {C_FUNC_SLOT, CPP_MEMBER_SLOT } slot_type_e;

// The abstract Slot interface
template<typename... Arguments> class ISlot
{
public:
  virtual ~ISlot() { }

  // Allows the slot to be called by the signal during firing.
  virtual void operator ()(Arguments... param) const = 0;

  // Allows the slot to be removed via comparison.
  virtual bool operator==(const ISlot<Arguments...> *slot) const = 0;

  //  copy consructor.
  virtual ISlot<Arguments...>* Clone() const = 0;
  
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

  ISlot<Arguments...>* Clone() const
  {
    return new FunctionSlot<Arguments...>(m_pfn);
  }

  void operator ()(Arguments... param) const
  {
    return (m_pfn)(param...);
  }

  bool operator==(const ISlot<Arguments...> *slot) const
  {
    if (slot && slot->SlotType() == ISlot<Arguments...>::m_slotType)
    {
      const FunctionSlot<Arguments...> *funct_slot = reinterpret_cast<const FunctionSlot<Arguments...> *>(slot);
      return ((nullptr != funct_slot) && (nullptr != funct_slot->m_funct)) == m_pfn;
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

  ISlot<Arguments...>* Clone() const
  {
    return new MemberSlot<ObjectType, Arguments...>(_obj, _funct);
  }

  void operator ()(Arguments... param) const
  {
    return (_obj->*_funct)(param...);
  }

  bool operator==(const ISlot<Arguments...> *slot) const
  {
    if (slot && slot->SlotType() == ISlot<Arguments...>::m_slotType)
    {
      const MemberSlot<ObjectType, Arguments...> *a_slot = reinterpret_cast<const MemberSlot<ObjectType, Arguments...> *>(slot);
      return ((nullptr != a_slot) && (a_slot->_obj == _obj) && (a_slot->_funct == _funct));
    }
    return false;
  }
};

// Signal interface, used for getting a signal from a class without knowing how many slots the signal can hold.
template<typename... Arguments> class ISignal
{
public:
  virtual ~ISignal()
  {
  }

  // How many slots this signal can hold
  virtual int MaxSlots() const = 0;
  
 // How many slots available from this signal
  virtual int AvailableSlots() const = 0;
  
  
  // Adds slot to list of connections.
  virtual void Connect(const ISlot<Arguments...>& slot) = 0;

  // Removes slot from list of connections.
  virtual void Disconnect(const ISlot<Arguments...>& slot) = 0;

  // Visits each of its listeners and executes them via operator().
  virtual void Emit(Arguments... param) const  = 0;
};

// The Signal class
// Maximum number of slots that this signal can hold is determine at design time, not growing
template<int MAX_SLOT, typename... Arguments> class Signal : public ISignal<Arguments...>
{
public:
  Signal() { }

  virtual ~Signal()
  {
    for (int i = 0; i < mNextSlot; ++i) 
      delete m_slots[i];
  }

    // How many slots this signal can hold
  int MaxSlots() const {return MAX_SLOT;}
  
  // How many slots available from this signal
  int AvailableSlots() const { return MAX_SLOT - mNextSlot;}

  void Connect(const ISlot<Arguments...>& slot)
  {
    if (mNextSlot < MAX_SLOT)
    {
      // Connect it up and away we go
      m_slots[mNextSlot++] = slot.Clone();
    }
  }
  
  void Disconnect(const ISlot<Arguments...>& slot)
  {
    for (int i = mNextSlot - 1; i >= 0; --i)
    {
      if (slot == m_slots[i])
      {
        delete m_slots[i];
        mNextSlot--;

        for (int j = i; j < mNextSlot; ++j)
          m_slots[j] = m_slots[j + 1];
        m_slots[mNextSlot] = nullptr;
      }
    }
  }

  void Emit(Arguments... param) const
  {
    for (int i = 0; i < mNextSlot; ++i) 
      (*m_slots[i])(param...);
  }

private:  
  ISlot<Arguments...> *m_slots[MAX_SLOT];
  int mNextSlot = 0;
  
};


