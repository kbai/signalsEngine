#pragma once

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  template <typename T>
  class IntrusiveSList
  {
  public:
    struct Hooks
    {
      mutable
  template <typename T>
  class IntrusiveSList
  {
  public:
    struct Hooks
    {
      mutable T* _next = nullptr;
    };

    class Iterator
    {
    public:
      void operator++() { p = &(*p)->_next; }

      T& operator*() { return **p; }

      T* operator->() { return *p; }

      operator bool() const { return *p != nullptr; }

    private:
      Iterator(T** p_) : p(p_) {}

      T** p;

      friend class IntrusiveSList;
    };

    class ConstIterator
    {
    public:
      ConstIterator(const Iterator& i) { p = i.p; }

      void operator++() { p = &(*p)->_next; }

      const T& operator*() { return **p; }

      const T* operator->() { return *p; }

      operator bool() const { return *p != nullptr; }

    private:
      ConstIterator(T* const* p_) : p(p_) {}

      T* const* p;

      friend class IntrusiveSList;
    };

    static T* unlink(Iterator i)
    {
      T* node = *(i.p);
      *(i.p) = node->_next;
      return node;
    }

    static void insertBefore(Iterator i, T* node)
    {
      T* next = *(i.p);
      *(i.p) = node;
      node->_next = next;
    }

    // Cannot be used on iterator not pointing to a node
    static void insertAfter(Iterator i, T* node)
    {
      T* next = (*(i.p))->_next;
      (*(i.p))->_next = node;
      node->_next = next;
    }

    IntrusiveSList() = default;
    IntrusiveSList(IntrusiveSList&& o) : m_head(o.m_head) { o.m_head = nullptr; }

    IntrusiveSList& operator=(IntrusiveSList&& o)
    {
      m_head = o.m_head;
      o.m_head = nullptr;
      return *this;
    }

    Iterator begin() { return &m_head; }

    ConstIterator begin() const { return &m_head; }

    T& front() { return *m_head; }

    void pushFront(T* node)
    {
      T* next = m_head;
      m_head = node;
      node->_next = next;
    }

    void removeFront() { m_head = m_head->_next; }

    template <typename TT, typename Pred>
    Iterator lowerBound(const TT& val, Pred pred)
    {
      T** p = &m_head;

      for (; *p; p = &((*p)->_next))
      {
        if (!pred(**p, val))
          return p;
      }

      return p;
    }

    template <typename TT, typename Pred>
    Iterator lowerBound(const TT& val, Pred pred, std::size_t& index)
    {
      T** p = &m_head;
      std::size_t i = 0;

      for (; *p; p = &((*p)->_next), ++i)
      {
        if (!pred(**p, val))
          break;
      }

      index = i;
      return p;
    }

    template <typename TFunc>
    void forEach(TFunc func)
    {
      for (T* p = m_head; p; p = p->_next)
        func(*p);
    }

    template <typename TFunc>
    void forEach(TFunc func) const
    {
      for (T* p = m_head; p; p = p->_next)
        func(*p);
    }

    bool empty() const { return m_head == nullptr; }

  private:
    T* m_head = nullptr;
  };

  //------------------------------------------------------------------------------------------------------------------//
} // end namespace muse2::util
