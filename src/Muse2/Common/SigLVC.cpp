#include "SigLVC.hpp"

#include "Exception.hpp"

#include <sstream>

namespace muse2
{
  //------------------------------------------------------------------------------------------------------------------//

  std::string SigLVC::buildShmemName(
      const std::string_view& instance, const SigName& sigName, const std::string_view& name)
  {
    std::stringstream ss;
    ss << "muse2-" << instance << "-lvc-";

    if (!name.empty())
      ss << name << '-';

    ss << sigName.str;

    return ss.str();
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigLVC::SigLVC(Local, SymbolVenueIndex capacity, SigSize maxSigSize)
    : m_lvc(Local(), capacity, calcElementSize(maxSigSize)), m_capacity(capacity)
  {}

  //------------------------------------------------------------------------------------------------------------------//

  SigLVC::SigLVC(SharedNew, const std::string_view& instance, const SigSpec& sigSpec, SymbolVenueIndex symbolCapacity,
      SigSize maxSigSize, bool failIfExists, const std::string_view& name)
    : m_capacity(symbolCapacity)
  {
    assert(sigSpec.name);
    assert(sigSpec.type);
    assert(maxSigSize);
    assert(symbolCapacity);

    try
    {
      m_lvc = ShmemLVC(SharedNew(), buildShmemName(instance, sigSpec.name, name), MAGIC, symbolCapacity,
          calcElementSize(maxSigSize), failIfExists,
          {sigSpec.name, sigSpec.type, sigSpec.dims.empty() ? SigDim(0) : sigSpec.dims[0]});
    }
    catch (const std::exception& ex)
    {
      RETHROW_EX(ex, std::runtime_error, "Could not create LVC for signal '" << sigSpec.name << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigLVC::SigLVC(SharedResume, const std::string_view& instance, const SigSpec& sigSpec,
      SymbolVenueIndex symbolCapacity, SigSize maxSigSize, const std::string_view& name)
    : m_capacity(symbolCapacity)
  {
    assert(sigSpec.name);
    // sigSpec.type - can be empty
    //assert(maxSigSize);
    assert(symbolCapacity);

    try
    {
      m_lvc = ShmemLVC(SharedResume(), buildShmemName(instance, sigSpec.name, name), MAGIC, symbolCapacity,
          maxSigSize ? calcElementSize(maxSigSize) : 0);

      const auto& header = m_lvc.getClientHeader();
      if (header.name != sigSpec.name)
        throw std::runtime_error("Unexpected Signal Name.");
      if (sigSpec.type && header.type != sigSpec.type)
        throw std::runtime_error("Unexpected Signal Type.");
      if ((!sigSpec.dims.empty() || header.maxVecSize) && (sigSpec.dims.empty() || sigSpec.dims[0] < header.maxVecSize))
        throw std::runtime_error("MaxVecSize is less than expected.");
    }
    catch (const std::exception& ex)
    {
      RETHROW_EX(ex, std::runtime_error, "Could not resume LVC for signal '" << sigSpec.name << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigLVC::SigLVC(SharedAttach, const std::string_view& instance, const SigName& sigName, const std::string_view& name)
  {
    assert(sigName);

    try
    {
      m_lvc = ShmemLVC(SharedAttach(), buildShmemName(instance, sigName, name), MAGIC);

      const auto& header = m_lvc.getClientHeader();
      if (header.name != sigName)
        throw std::runtime_error("Unexpected Signal Name.");

      m_capacity = m_lvc.getCapacity();
    }
    catch (const std::exception& ex)
    {
      RETHROW_EX(ex, std::runtime_error, "Could not attach to LVC for signal '" << sigName << "'.");
    }
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigLVC::SigLVC(SigLVC&& o) noexcept : m_lvc(std::move(o.m_lvc)), m_capacity(o.m_capacity) { o.m_capacity = 0; }

  //------------------------------------------------------------------------------------------------------------------//

  SigLVC& SigLVC::operator=(SigLVC&& o) noexcept
  {
    m_lvc = std::move(o.m_lvc);
    m_capacity = o.m_capacity;
    o.m_capacity = 0;
    return *this;
  }

  //------------------------------------------------------------------------------------------------------------------//

  SigSpec SigLVC::getSigSpec() const
  {
    auto& h = m_lvc.getClientHeader();

    SigSpec sigSpec{h.name, h.type};

    if (h.maxVecSize)
    {
      sigSpec.dims.reserve(1);
      sigSpec.dims.push_back(h.maxVecSize);
    }

    return sigSpec;
  }
}

  //------------------------------------------------------------------------------------------------------------------//
