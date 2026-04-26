#pragma once

#include <cassert>
#include <cstdlib>
#include <iterator>

namespace muse2::util
{
  //------------------------------------------------------------------------------------------------------------------//

  /**
   * Trivially copyable intrusive doubly-link list.
   *
   * Only forward iterators are supported.
   * Allows unlinking of an element in constant time.
   * `size()` is non constant time (linear).
   *
   * @tparam T
   */
  template <typename T>
  class IntrusiveList
  {
  private:
    template <typename TT>
    class IteratorT
    {
    public:
      using iterator_category = std::forward_iterator_tag;
      using value_type = TT;
      using difference_type = std::ptrdiff_t;
      using pointer = TT*;
      using reference = TT&;

      IteratorT() = default;

      reference operator*() noexcept { return *m_ptr; }
      pointer operator->() noexcept { return m_ptr; }

      IteratorT& operator++() noexcept
      {
        m_ptr = m_ptr->_next;
        return *this;
      }
      IteratorT& operator--() noexcept
      {
        m_ptr = m_ptr->_prev;
        return *this;
      }

      bool operator==(const IteratorT& o) const noexcept { return m_ptr == o.m_ptr; }
      bool operator!=(const IteratorT& o) const noexcept { return m_ptr != o.m_ptr; }

    private:
      explicit IteratorT(pointer ptr) : m_ptr(ptr) {}

      pointer m_ptr = nullptr;

      friend class IntrusiveList;
    };

    template <typename TT>
    class ReverseIteratorT
    {
    public:
      using iterator_category = std::forward_iterator_tag;
      using value_type = TT;
      using difference_type = std::ptrdiff_t;
      using pointer = TT*;
      using reference = TT&;

      ReverseIteratorT() = default;

      reference operator*() noexcept { return *m_ptr; }
      pointer operator->() noexcept { return m_ptr; }

      ReverseIteratorT& operator++() noexcept
      {
        m_ptr = m_ptr->_prev;
        return *this;
      }
      ReverseIteratorT& operator--() noexcept
      {
        m_ptr = m_ptr->_next;
        return *this;
      }

      bool operator==(const ReverseIteratorT& o) const noexcept { return m_ptr == o.m_ptr; }
      bool operator!=(const ReverseIteratorT& o) const noexcept { return m_ptr != o.m_ptr; }

    private:
      explicit ReverseIteratorT(pointer ptr) : m_ptr(ptr) {}

      pointer m_ptr = nullptr;

      friend class IntrusiveList;
    };

  public:
    using size_type = std::size_t;
    using Iterator = IteratorT<T>;
    using ConstIterator = IteratorT<std::add_const_t<T>>;
    using ReverseIterator = ReverseIteratorT<T>;
    using ConstReverseIterator = ReverseIteratorT<std::add_const_t<T>>;

    class Hooks
    {
    public:
      Hooks() { setUnlinked(); }
      Hooks(Hooks&) = delete;
      Hooks(Hooks&&) = delete;

      ~Hooks() = default;

      Hooks& operator=(const Hooks&) = delete;
      Hooks& operator=(Hooks&&) = delete;

      bool isLinked() const { return _prev != static_cast<const T*>(this); }

      Iterator toIterator() { return Iterator(static_cast<T*>(this)); }
      ConstIterator toIterator() const { return Iterator(static_cast<T*>(this)); }
      ConstIterator toConstIterator() const { return Iterator(static_cast<const T*>(this)); }

    private:
      void setUnlinked() const
      {
        _prev = const_cast<T*>(static_cast<const T*>(this)); // NOLINT(cppcoreguidelines-pro-type-const-cast)
      }

      mutable T* _prev; // NOLINT(readability-identifier-naming)
      mutable T* _next; // NOLINT(readability-identifier-naming)

      friend class IntrusiveList;
    };

    IntrusiveList() = default;

    ~IntrusiveList() noexcept
    {
      T* ptr = m_firstPtr;

      while (ptr)
      {
        auto nextPtr = ptr->_next;
        ptr->setUnlinked();
        ptr = nextPtr;
      }
    }

    IntrusiveList(const IntrusiveList& o) = delete;

    IntrusiveList(IntrusiveList&& o) noexcept : m_firstPtr(o.m_firstPtr), m_lastPtr(o.m_lastPtr)
    {
      o.m_firstPtr = nullptr;
      o.m_lastPtr = nullptr;
    }

    IntrusiveList& operator=(const IntrusiveList& o) = delete;

    IntrusiveList& operator=(IntrusiveList&& o) noexcept
    {
      if (this != &o)
      {
        this->~IntrusiveList();
        m_firstPtr = o.m_firstPtr;
        m_lastPtr = o.m_lastPtr;
        o.m_firstPtr = nullptr;
        o.m_lastPtr = nullptr;
      }

      return *this;
    }

    bool empty() const noexcept { return m_firstPtr == nullptr; }

    size_type size() const
    {
      size_type size = 0;
      auto endItr = cend();

      for (auto i = cbegin(); i != endItr; ++i)
        ++size;

      return size;
    }

    Iterator begin() noexcept { return Iterator(m_firstPtr); }
    Iterator end() noexcept { return Iterator(nullptr); }

    ConstIterator begin() const noexcept { return ConstIterator(m_firstPtr); }
    ConstIterator end() const noexcept { return ConstIterator(nullptr); }

    ConstIterator cbegin() const noexcept { return ConstIterator(m_firstPtr); }
    ConstIterator cend() const noexcept { return ConstIterator(nullptr); }

    ReverseIterator rbegin() noexcept { return ReverseIterator(m_lastPtr); }
    ReverseIterator rend() noexcept { return ReverseIterator(nullptr); }

    ConstReverseIterator rbegin() const noexcept { return ConstReverseIterator(m_lastPtr); }
    ConstReverseIterator rend() const noexcept { return ConstReverseIterator(nullptr); }

    ConstReverseIterator crbegin() const noexcept { return ConstReverseIterator(m_lastPtr); }
    ConstReverseIterator crend() const noexcept { return ConstReverseIterator(nullptr); }

    T& front() noexcept { return *m_firstPtr; }
    const T& front() const noexcept { return *m_firstPtr; }

    T& back() noexcept { return *m_lastPtr; }
    const T& back() const noexcept { return *m_lastPtr; }

    template <typename TFunc>
    void forEach(TFunc func)
    {
      auto endItr = end();

      for (auto i = begin(); i != endItr; ++i)
        func(*i);
    }

    template <typename TFunc>
    void forEach(TFunc func) const
    {
      auto endItr = cend();

      for (const auto i = cbegin(); i != endItr; ++i)
        func(*i);
    }

    void unlink(const T& node) noexcept
    {

      assert(node.isLinked());

      auto prevNodePtr = node._prev;
      auto nextNodePtr = node._next;

      if (prevNodePtr)
        prevNodePtr->_next = node._next;
      else
        m_firstPtr = nextNodePtr;

      if (nextNodePtr)
        nextNodePtr->_prev = prevNodePtr;
      else
        m_lastPtr = prevNodePtr;

      node.setUnlinked();
    }

    void pushFront(T& node) noexcept
    {
      assert(!node.isLinked());

      if (m_firstPtr)
        m_firstPtr->_prev = &node;

      node._prev = nullptr;
      node._next = m_firstPtr;

      m_firstPtr = &node;

      if (m_lastPtr == nullptr)
        m_lastPtr = &node;
    }

    void pushBack(T& node) noexcept
    {
      assert(!node.isLinked());

      if (m_lastPtr)
        m_lastPtr->_next = &node;

      node._prev = m_lastPtr;
      node._next = nullptr;

      m_lastPtr = &node;

      if (m_firstPtr == nullptr)
        m_firstPtr = &node;
    }

    void insert(Iterator pos, T& node) noexcept
    {
      assert(!node.isLinked());

      auto prevNodePtr = (pos!= end()) ? pos->_prev : m_lastPtr;

      if (prevNodePtr)
        prevNodePtr->_next = &node;
      else
        m_firstPtr = &node;

      node._prev = prevNodePtr;
      node._prev = prevNodePtr;

      if (pos != end())
      {
        pos->_prev = &node;
        node._next = &*pos;
      }
      else
      {
        node._next = nullptr;
        m_lastPtr = &node;
      }
    }

    void popFront() noexcept
    {
      assert(!empty());
      auto nodePtr = m_firstPtr;
      m_firstPtr = nodePtr->_next;

      if (m_firstPtr != nullptr)
        m_firstPtr->_prev = nullptr;

      if (nodePtr->_next == nullptr)
      {
        assert(m_lastPtr == nodePtr);
        m_lastPtr = nodePtr->_prev;
      }

      nodePtr->setUnlinked();
    }

    void popBack() noexcept
    {
      assert(!empty());
      auto nodePtr = m_lastPtr;
      m_lastPtr = nodePtr->_prev;

      if (m_lastPtr != nullptr)
        m_lastPtr->_next = nullptr;

      if (nodePtr->_prev == nullptr)
      {
        assert(m_firstPtr == nodePtr);
        m_firstPtr = nodePtr->_next;
      }

      nodePtr->setUnlinked();
    }

    void clear()
    {
      auto nodePtr = m_firstPtr;

      while (nodePtr)
      {
        auto nextPtr = nodePtr->_next;
        nodePtr->setUnlinked();
        nodePtr = nextPtr;
      }

      m_firstPtr = nullptr;
      m_lastPtr = nullptr;
    }

    void validate() const
    {
      if (m_firstPtr)
      {
        assert(m_firstPtr->_prev == nullptr);
      }
      if (m_lastPtr)
      {
        assert(m_lastPtr->_next == nullptr);
      }

      for (auto nodePtr = m_firstPtr; nodePtr; nodePtr = nodePtr->_next)
      {
        if (nodePtr->_prev == nullptr)
        {
          assert(nodePtr == m_firstPtr);
        }
        if (nodePtr->_next == nullptr)       {
          assert(nodePtr == m_firstPtr);
        }
        if (nodePtr->_next == nullptr)
        {
          assert(nodePtr == m_lastPtr);
        }
      }
    }

  private:
    T* m_firstPtr = nullptr;
    T* m_lastPtr = nullptr;
  };
}

  //------------------------------------------------------------------------------------------------------------------//
