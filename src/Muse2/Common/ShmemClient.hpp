#pragma once

#include "PriceBookLVC.hpp"
#include "ShmemInstanceInfo.hpp"
#include "SigConflRingBuffer.hpp"
#include "SigLVC.hpp"
#include "SigRingBuffer.hpp"
#include "SymbolTable.hpp"

#include <map>
#include <mutex>
#include <string>
#include <string_view>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  class ShmemClient
  {
  public:
    explicit ShmemClient(const std::string_view& instance);

    const std::string& getInstanceName() const { return m_instance; }

    const ShmemInstanceInfo& getInstanceInfo() const { return m_instanceInfo; }

    const SymbolTable& getSymbolTable() const { return m_symbolTable; }

    const PriceBookLVC& getBookLvc();

    const SigRingBuffer& getRingBuffer(const std::string_view& name)
    {
      return getCachedObject(name, m_ringBuffers, m_rbMutex);
    }

    const SigConflRingBuffer& getConflRingBuffer(const std::string_view& name)
    {
      return getCachedObject(name, m_conflRingBuffers, m_conflRbMutex);
    }

    const SigLVC& getLVC(const std::string_view& name) { return getCachedObject(name, m_lvcs, m_lvcMutex); }

    bool checkInstanceAlive() const;

  private:
    std::string m_instance;
    ShmemInstanceInfo m_instanceInfo;
    SymbolTable m_symbolTable;

    PriceBookLVC m_bookLvc;
    std::mutex m_bookLvcMutex;

    std::map<std::string, std::unique_ptr<SigRingBuffer>, std::less<>> m_ringBuffers;
    std::mutex m_rbMutex;

    std::map<std::string, std::unique_ptr<SigConflRingBuffer>, std::less<>> m_conflRingBuffers;
    std::mutex m_conflRbMutex;

    std::map<std::string, std::unique_ptr<SigLVC>, std::less<>> m_lvcs;
    std::mutex m_lvcMutex;

    template <typename TTransportMap>
    const typename TTransportMap::mapped_type::element_type& getCachedObject(
        const std::string_view& name, TTransportMap& map, std::mutex& mutex)
    {
      std::scoped_lock lock(mutex);

      auto itr = map.find(name);
      if (itr == map.end())
      {
        itr = map.emplace(name,
                     std::make_unique<typename TTransportMap::mapped_type::element_type>(
                         SharedAttach(), m_instance, name))
                  .first;
      }

      return *itr->second;
    }
  };

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2
