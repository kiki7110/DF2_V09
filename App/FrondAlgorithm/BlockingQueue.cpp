#include "Process.h"

template<typename T>
size_t Queue<T>::size() const
{
  std::unique_lock<std::mutex> lock(_mutex);
  return _queue.size();
}

template<typename T>
bool  Queue<T>::empty() const
{
  std::unique_lock<std::mutex> lock(_mutex);
  return _queue.empty();
}

template<typename T>
void  Queue<T>::push(const T& elem)
{
  {
    std::unique_lock<std::mutex> lock(_mutex);
    _queue.push(elem);
  }
  _not_empty.notify_all();
}

template<typename T>
void  Queue<T>::pop()
{
  {
    std::unique_lock<std::mutex> lock(_mutex);

    // wait while the queue is empty
    while (_queue.size() == 0) {
      _not_empty.wait(lock);
    }
    _queue.pop();
  }
}

// pop with milliseconds timeout
template<typename T>
bool  Queue<T>::try_pop(T& val, int ms)
{
  std::unique_lock<std::mutex> lock(_mutex);
  while (_queue.empty())
  {
    _not_empty.wait_for(lock, std::chrono::milliseconds(ms));
    return false;
  }

  val = _queue.front();
  _queue.pop();
  return true;
}

template<typename T>
const T& Queue<T>::front()
{
  std::unique_lock<std::mutex> lock(_mutex);

  // wait while the queue is empty
  while (_queue.size() == 0) {
    _not_empty.wait(lock);
  }
  return _queue.front();
}

template<typename T>
bool  Queue<T>::try_front(T& val, int ms)
{
  std::unique_lock<std::mutex> lock(_mutex);
  while (_queue.empty())
  {
    _not_empty.wait_for(lock, std::chrono::milliseconds(ms));
    return false;
  }

  val = _queue.front();
  return true;
}
template<typename T>
const T& Queue<T>::back()
{
  std::unique_lock<std::mutex> lock(_mutex);

  // wait while the queue is empty
  while (_queue.size() == 0) {
    _not_empty.wait(lock);
  }
  return _queue.back();
}


