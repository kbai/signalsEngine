#include "ShmemLVCPackPublisher.hpp"

#include <Muse2/Common/Registry.hpp>

#include <Muse2/StdSig/FloatSignal.hpp>
#include <Muse2/StdSig/FloatVectorSignal.hpp>
#include <Muse2/StdSig/IntSignal.hpp>

#include <cstddef>

namespace muse2::comp
{
  //------------------------------------------------------------------------------------------------------------------//

  ShmemLVCPackPublisher::ShmemLVCPackPublisher(Engine& engine, const tinyxml2::XMLElement& config)
    : NodeBase(engine, config)
  {
    if (m_engine.isExported() == false)
      THROW_CONFIG_EX_XML("Data exporting is not enabled.", config);

    constexpr auto ATTR_OUTPUT_SIG_NAME = "OutputSigName";
    constexpr auto ATTR_CLEAR_ON_RESUME = "ClearOnResume";
    constexpr auto ATTR_PACK_VENUES = "PackVenues";

    XMLConfig::parseAttribute(config, ATTR_OUTPUT_SIG_NAME, m_outSigName);
    XMLConfig::parseAttribute(config, ATTR_CLEAR_ON_RESUME, m_clearOnResume, true);

    m_inSigNames = XMLConfig::parseListConfig<SigName>(config, "Input", m_engine, XMLConfig::OPT_REQUIRED);

    XMLConfig::parseAttribute(config, ATTR_PACK_VENUES, m_packVenues, false);

    m_outSigDim = (m_packVenues ? m_symbolTable.getVenueCapacity() : 1) * m_inSigNames.size();
    m_outSigSize = FloatVectorSignal::getSigSize(m_outSigDim);

    m_sigCount = m_inSigNames.size();
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ShmemLVCPackPublisher::onSignalReg(const SigName& sigName, const SigType& sigType)
  {
    auto itr = std::find(m_inSigNames.begin(), m_inSigNames.end(), sigName);

    if (itr == m_inSigNames.end())
      return;

    uint32_t sigIndex = itr - m_inSigNames.begin();

    if (sigType == FloatSignal::TYPE)
      subscribe<FloatSignal>(sigIndex, sigName);
    else if (sigType == IntSignal::TYPE)
      subscribe<IntSignal>(sigIndex, sigName);
    else
    {
      THROW_CONFIG_EX_XML("Unexpected type of input signal '" << sigName << "' (expected: " << IntSignal::TYPE << " or "
                                                              << FloatSignal::TYPE << ", actual: " << sigType << ").",
          *m_configPtr);
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  void ShmemLVCPackPublisher::postInitialize() { createLvc(); }

  //------------------------------------------------------------------------------------------------------------------//

  void ShmemLVCPackPublisher::createLvc()
  {
    //----------------------------------------------------------------------------------------------------------------//
    // Create LVC
    //----------------------------------------------------------------------------------------------------------------//

    try
    {
      const auto capacity = m_packVenues ? m_symbolTable.getSymbolCapacity() : m_symbolTable.getSymbolVenueCapacity();

      switch (m_engine.getStartupMode())
      {
        case StartupMode::NEW:
          m_lvc = SigLVC(SharedNew(), m_engine.getInstance(), {m_outSigName, FloatVectorSignal::TYPE, m_outSigSize},
              capacity, true);
          break;

        case StartupMode::FORCE_NEW:
          m_lvc = SigLVC(SharedNew(), m_engine.getInstance(), {m_outSigName, FloatVectorSignal::TYPE, m_outSigSize},
              capacity, false);
          break;

        case StartupMode::RESUME:
          m_lvc = SigLVC(
              SharedResume(), m_engine.getInstance(), {m_outSigName, FloatVectorSignal::TYPE, m_outSigSize}, capacity);

          if (m_clearOnResume)
          {
            for (uint32_t si = 0; si < capacity; si++)
              m_lvc.clear(si);
          }

          break;
      }
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX_XML(ex, "Could not create LVC for signal '" << m_outSigName << "'.", *m_configPtr);
    }

    LOG4CXX_INFO(m_logger, "Created LVC for signal '" << m_outSigName << "'.");
  }

  //------------------------------------------------------------------------------------------------------------------//

  // TODO: what to do on bad signal?
  // NOLINTNEXTLINE(readability-identifier-naming)
  void ShmemLVCPackPublisher::onBadSignal_Signals(
      uint32_t sigIndex, SymbolVenueIndex symbolVenueIndex, NanoTimestamp time)
  {
    auto writeHandle = m_lvc.getWriteHandle(symbolVenueIndex);

    writeHandle.lock();

    auto sigPtr = reinterpret_cast<FloatVectorSignal*>(writeHandle.getSigMem()); // NOLINT

    std::memcpy(&sigPtr->h.time, &time, sizeof(NanoTimestamp));
    std::memset(sigPtr->values + sigIndex, 0, sizeof(double));

    writeHandle.setFilled(true);

    writeHandle.unlock();
  }

  //------------------------------------------------------------------------------------------------------------------//

  // TODO: what to do on bad signal?
  // NOLINTNEXTLINE(readability-identifier-naming)
  void ShmemLVCPackPublisher::onBadSignal_SignalsVenues(
      uint32_t sigIndex, SymbolVenueIndex symbolVenueIndex, NanoTimestamp time)
  {
    auto venueIndex = m_symbolTable.toVenueIndex(symbolVenueIndex);

    auto slotIndex = venueIndex * m_sigCount + sigIndex;

    auto writeHandle = m_lvc.getWriteHandle(m_symbolTable.toVenuelessSymbolVenueIndex(symbolVenueIndex));

    writeHandle.lock();

    auto sigPtr = reinterpret_cast<FloatVectorSignal*>(writeHandle.getSigMem()); // NOLINT

    std::memcpy(&sigPtr->h.time, &time, sizeof(NanoTimestamp));
    std::memset(sigPtr->values + slotIndex, 0, sizeof(double));

    writeHandle.setFilled(true);

    writeHandle.unlock();
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TInSig>
  void ShmemLVCPackPublisher::subscribe(uint32_t sigIndex, const SigName& sigName)
  {
    if (m_packVenues == false)
    {
      NodeBase::subscribe<TInSig>(
          sigName,
          [sigIndex, this](const SigName&, SymbolVenueIndex symbolVenueIndex, const SharedSig<TInSig>& sigPtr) {
            onSignal_Signals<TInSig>(sigIndex, symbolVenueIndex, *sigPtr);
            return true;
          },
          [sigIndex, this](const SigName&, SymbolVenueIndex symbolVenueIndex, NanoTimestamp ts) {
            onBadSignal_Signals(sigIndex, symbolVenueIndex, ts);
          });
    }
    else
    {
      NodeBase::subscribe<TInSig>(
          sigName,
          [sigIndex, this](const SigName&, SymbolVenueIndex symbolVenueIndex, const SharedSig<TInSig>& sigPtr) {
            onSignal_SignalsVenues<TInSig>(sigIndex, symbolVenueIndex, *sigPtr);
            return true;
          },
          [sigIndex, this](const SigName&, SymbolVenueIndex symbolVenueIndex, NanoTimestamp ts) {
            onBadSignal_SignalsVenues(sigIndex, symbolVenueIndex, ts);
          });
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TInSig>
  // NOLINTNEXTLINE(readability-identifier-naming)
  void ShmemLVCPackPublisher::onSignal_Signals(uint32_t sigIndex, SymbolVenueIndex symbolVenueIndex, const TInSig& sig)
  {
    auto writeHandle = m_lvc.getWriteHandle(symbolVenueIndex);

    writeHandle.lock();

    auto lvcSigBytePtr = reinterpret_cast<std::byte*>(writeHandle.getSigMem()); // NOLINT
    std::byte* pField;

    if (_unlikely(!writeHandle.getFilled()))
    {
      static_assert(std::is_same_v<decltype(m_outSigSize), decltype(SigHeader::sigSize)>);
      pField = lvcSigBytePtr + offsetof(FloatVectorSignal, h.sigSize);
      std::memcpy(pField, &m_outSigSize, sizeof(m_outSigSize));

      static_assert(std::is_same_v<decltype(m_outSigDim), decltype(FloatVectorSignal::size)>);
      pField = lvcSigBytePtr + offsetof(FloatVectorSignal, size);
      std::memcpy(pField, &m_outSigDim, sizeof(m_outSigDim));

      writeHandle.setFilled(true);
    }

    pField = lvcSigBytePtr + offsetof(FloatVectorSignal, h.time);
    std::memcpy(pField, &sig.h.time, sizeof(NanoTimestamp));

    double val = sig.value;
    pField = lvcSigBytePtr + offsetof(FloatVectorSignal, values) + sigIndex * sizeof(double);
    std::memcpy(pField, &val, sizeof(double));

    writeHandle.unlock();
  }

  //------------------------------------------------------------------------------------------------------------------//

  template <typename TInSig>
  // NOLINTNEXTLINE(readability-identifier-naming)
  void ShmemLVCPackPublisher::onSignal_SignalsVenues(
      uint32_t sigIndex, SymbolVenueIndex symbolVenueIndex, const TInSig& sig)
  {
    auto venueIndex = m_symbolTable.toVenueIndex(symbolVenueIndex);

    auto slotIndex = venueIndex * m_sigCount + sigIndex;

    auto writeHandle = m_lvc.getWriteHandle(m_symbolTable.toVenuelessSymbolVenueIndex(symbolVenueIndex));

    writeHandle.lock();

    auto lvcSigBytePtr = reinterpret_cast<std::byte*>(writeHandle.getSigMem()); // NOLINT
    std::byte* pField;

    if (_unlikely(!writeHandle.getFilled()))
    {
      static_assert(std::is_same_v<decltype(m_outSigSize), decltype(SigHeader::sigSize)>);
      pField = lvcSigBytePtr + offsetof(FloatVectorSignal, h.sigSize);
      std::memcpy(pField, &m_outSigSize, sizeof(m_outSigSize));

      static_assert(std::is_same_v<decltype(m_outSigDim), decltype(FloatVectorSignal::size)>);
      pField = lvcSigBytePtr + offsetof(FloatVectorSignal, size);
      std::memcpypField, &m_outSigDim, sizeof(m_outSigDim));

      writeHandle.setFilled(true);
    }

    pField = lvcSigBytePtr + offsetof(FloatVectorSignal, h.time);
    std::memcpy(pField, &sig.h.time, sizeof(NanoTimestamp));

    double val = sig.value;
    pField = lvcSigBytePtr + offsetof(FloatVectorSignal, values) + slotIndex * sizeof(double);
    std::memcpy(pField, &val, sizeof(double));

    writeHandle.unlock();
  }

  //------------------------------------------------------------------------------------------------------------------//

  REGISTER_NODE_TYPE({}, "ShmemLVCPackPublisher", [](Engine& engine, const tinyxml2::XMLElement& config) {
    return std::make_unique<ShmemLVCPackPublisher>(engine, config);
  });

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2::comp
