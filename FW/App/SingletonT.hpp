/*----------------------------------------------------------*\
*  Template for a class which can only have one instance
*  Usage:
    // decalre
    class A: public SingletonT<A>
    {
      friend class StatisSingleton<A>;
      public:
        //.....
      protected:
        A() {}     // ensure
        ~A() {}
    };
    //To use:
    A* pA = A::Instance();
 * Important - singleton object must not do hardware related initialization
               in its constructor (and its members' constructor). THis is because
               the static '_inst' is constructed before entering 'main'
\*---------------------------------------------------------*/
#pragma once
#include <cstdint>

template <typename T>
class SingletonT
{
public:
  static T* Instance()
  {
    if (nullptr == mInst)
    {
      mInst = new T();
    }
    return mInst;
  }
  static void Destroy()
  {
		if (nullptr != mInst)
			delete mInst;
		mInst = nullptr;
	}	

protected:
  SingletonT<T>() {}
  static T* mInst;
};
template<typename T> T* SingletonT<T>::mInst = nullptr;
