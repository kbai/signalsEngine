#include "SigRingBuffer.hpp"

#include "Exception.hpp"

#include <Muse2/Util/Misc.hpp>

#include <sstream>

#include <boost/interprocess/shared_memory_object.hpp>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  std::string SigRingBuffer::buildShmemName(const std::string_view& instance, const std::string_view& name)
  {
    std::stringstream ss;
    ss << "muse2-" << instance << "-rb-" << name;
    return ss.str();
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigRingBuffer::SigRingBuffer(SharedNew, const std::string_view& instance, const std::string_view& name,
      uint32_t rbCapacity, const std::vector<std::tuple<SigSpec, SigSize>>& sigSpecsAndSizes, bool failIfExists)
  {
    assert(!name.empty());
    assert(rbCapacity);
    assert(!sigSpecsAndSizes.empty());

    try
    {
      auto sigCount = sigSpecsAndSizes.size();

      SigSize maxSigSize = 0;
      std::for_each(sigSpecsAndSizes.begin(), sigSpecsAndSizes.end(), [&](auto& sigSpecAndSize) {
        auto sigSize = std::get<SigSize>(sigSpecAndSize);
        assert(sigSize);
        maxSigSize = std::max(maxSigSize, sigSize);
      });

      m_ringBuffer = util::ShmemRingBuffer(
          SharedNew(), buildShmemName(instance, name), MAGIC, calcRecordSize(maxSigSize), rbCapacity,
          calcHeaderSize(sigCount),
          [&](void* buf) {
            auto h = reinterpret_cast<Header*>(buf); // NOLINT
            h->sigCount = sigCount;
            for (std::size_t i = 0; i < sigCount; i++)
            {
              auto& sigSpec = std::get<SigSpec>(sigSpecsAndSizes[i]);
              h->sigSpecs[i].name = sigSpec.name;
              h->sigSpecs[i].type = sigSpec.type;
              h->sigSpecs[i].maxVecSize = sigSpec.dims.empty() ? SigDim(0) : sigSpec.dims[0];
            }
          },
          failIfExists);
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Could not create Ring Buffer '" << name << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigRingBuffer::SigRingBuffer(SharedResume, const std::string_view& instance, const std::string_view& name,
      uint32_t rbCapacity, const std::vector<std::tuple<SigSpec, SigSize>>& sigSpecsAndSizes)
  {
    assert(!name.empty());
    assert(rbCapacity);

    try
    {
      m_ringBuffer = util::ShmemRingBuffer(
          SharedResume(), buildShmemName(instance, name), MAGIC, sizeof(Record), rbCapacity, [](void* headerBuf) {
            auto headerPtr = reinterpret_cast<Header*>(headerBuf); // NOLINT
            return calcHeaderSize(headerPtr->sigCount);
          });

      // Check signals
      auto headerPtr = reinterpret_cast<const Header*>(m_ringBuffer.getClientHeader()); // NOLINT

      SigSize maxSigSize = 0;

      // Make sure that all expected signames are listed in the header of the ring buffer.
      for (auto& expSigSpecAndSize : sigSpecsAndSizes)
      {
        maxSigSize = std::max(maxSigSize, std::get<SigSize>(expSigSpecAndSize));

        auto& expSigSpec = std::get<SigSpec>(expSigSpecAndSize);
        auto& sigName = expSigSpec.name;

        auto itr = std::find_if(headerPtr->sigSpecs + 0, headerPtr->sigSpecs + headerPtr->sigCount,
            [&](auto& st) { return st.name == sigName; });

        if (itr != headerPtr->sigSpecs + headerPtr->sigCount)
        {
          auto& actSigSpec = *itr;

          if (actSigSpec.type != expSigSpec.type)
          {
            std::stringstream ss;
            ss << "Unexpected type of signal " << sigName << ": (expected: " << expSigSpec.type
               << ", actual=" << actSigSpec.type << ").";
            throw std::runtime_error(ss.str());
          }

          if ((!expSigSpec.dims.empty() || actSigSpec.maxVecSize)
              && (expSigSpec.dims.empty() || expSigSpec.dims[0] > actSigSpec.maxVecSize))
          {
            std::stringstream ss;
            ss << "Max vector size of signal " << sigName
               << " is less then expected: (expected: " << (expSigSpec.dims.empty() ? 0 : expSigSpec.dims[0])
               << ", actual=" << actSigSpec.maxVecSize << ").";
            throw std::runtime_error(ss.str());
          }
        }
        else
        {
          std::stringstream ss;
          ss << "Signal '" << sigName << "' is not in expected.";
          throw std::runtime_error(ss.str());
        }
      }

      if (getMaxSigSize() < maxSigSize)
      {
        std::stringstream ss;
        ss << "Max accepted signal size is less than expected (expected=" << maxSigSize
           << ", actual=" << getMaxSigSize() << ").";
        throw std::runtime_error(ss.str());
      }
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Could not resume Ring Buffer '" << name << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigRingBuffer::SigRingBuffer(SharedAttach, const std::string_view& instance, const std::string_view& name)
  {
    assert(!name.empty());

    try
    {
      m_ringBuffer = util::ShmemRingBuffer(SharedAttach(), buildShmemName(instance, name), MAGIC, [](void* headerBuf) {
        auto headerPtr = reinterpret_cast<Header*>(headerBuf); // NOLINT
        return calcHeaderSize(headerPtr->sigCount);
      });
    }
    catch (const std::exception& ex)
    {
      RETHROW_CONFIG_EX(ex, "Could not attach to Ring Buffer '" << name << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigRingBuffer::SigRingBuffer(muse2::SigRingBuffer&& o) noexcept : m_ringBuffer(std::move(o.m_ringBuffer)) {}

  //------------------------------------------------------------------------------------------------------------------//

  std::vector<SigSpec> SigRingBuffer::getSignalSpecs() const
  {
    assert(isInitialized());

    std::vector<SigSpec> v;

    auto headerPtr = reinterpret_cast<const Header*>(m_ringBuffer.getClientHeader()); // NOLINT

    v.reserve(headerPtr->sigCount);

    std::for_each(headerPtr->sigSpecs + 0, headerPtr->sigSpecs + headerPtr->sigCount, [&](const auto& s) {
      SigDims sigDims;
      if (s.maxVecSize)
      {
        sigDims.reserve(1);
        sigDims.push_back(s.maxVecSize);
      }
      v.push_back({s.name, s.type, sigDims});
    });

    return v;
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigRingBuffer& SigRingBuffer::operator=(muse2::SigRingBuffer&& o) noexcept
  {
    m_ringBuffer = std::move(o.m_ringBuffer);
    return *this;
  }

  //------------------------------------------------------------------------------------------------------------------//
} // namespace muse2
