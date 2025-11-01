/***********************************************************\
* Generic fixed depth circular queue
* Usage example:
*
*   #include "CQueueT.h"
*
*   CircularQueueT<type, 8> q;  // 'type' queue with depth of 8
*   type t, ta[3];
*   if (q.Enqueue(t))   // return false if full
*     q.dequeue(t);     // take a reference of 'type'
*
*   q.Enqueue(ta, 3);   // enqueue an array of 3
*
\***********************************************************/
#pragma once

#include <stdint.h>
#include <stdbool.h>
#include <string.h>

// !When T is not a premitive type, a copy constructor is required
template <typename T, uint32_t N>
class CircularQueueT
{
public:
  CircularQueueT()
  {
    m_depth = N;
    m_w = m_r = 0;
    m_over = 0;
    memset((void*)&m_data[0], 0, N * sizeof(T));
  }

  virtual ~CircularQueueT() { }

  bool Enqueue(T ele)
  {
    if (m_w < (m_r + m_depth))
    {
      m_data[m_w % m_depth] = ele;
      m_w++;
      return true;
    }
    m_over++;
    return false;
  }


  // return an element
  bool Dequeue(T& ele)
  {
    if (m_w > m_r)
    {
      ele = m_data[m_r % m_depth];;
      m_r++;
      return true;
    }
    return false;
  }

  uint32_t Count()
  {
    return (uint32_t)(m_w - m_r);
  }

  uint32_t SpaceAvailable()
  {
    return m_depth + m_r - m_w;
  }

  void Reset()
  {
    m_over = 0;
    m_w = m_r = 0;
    memset((void*)&m_data[0], 0, N * sizeof(T));
  }

  __inline bool IsFull()
  {
    return (m_w == (m_r + m_depth));
  }
  __inline bool IsEmpty()
  {
    return (m_r == m_w);
  }
  __inline uint32_t GetNumErrors()
  {
    return m_over;
  }

protected:
  uint32_t m_r, m_w, m_depth;
  uint32_t m_over;
  T m_data[N];
};

