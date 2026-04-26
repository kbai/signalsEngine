#include "TraderParamsSignal.hpp"

#include <Muse2/Common/KdbTraits.hpp>

#include <Muse2/Common/Registry.hpp>

#include <cmath>

// NOLINTNEXTLINE(cppcoreguidelines-macro-usage)
#define KXVER 3
#include <k.h>

namespace muse2::comp
{
  REGISTER_SIGNAL_TYPE(TraderParamsSignal);

  void TraderParamsSignal::prettyPrint(std::ostream& os, const SigHeader& sig)
  {
    // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
    const auto& s = reinterpret_cast<const TraderParamsSignal&>(sig);
    for (uint8_t i = 0; i < s.count; ++i)
    {
      if (i)
        os << ',';
      os << s.keys[i].str << '=' << s.values[i];
    }
  }

  void TraderParamsSignal::csvPrint(std::ostream& os, const SigHeader& sig)
  {
    prettyPrint(os, sig);
  }

  namespace
  {
    void defineKdbSchema(kdbtraits::SchemaBuilder& builder)
    {
      builder.addDict("params");
    }

    bool writeSignal(kdbtraits::Buffer& buffer, const SigHeader& sig)
    {
      // NOLINTNEXTLINE(cppcoreguidelines-pro-type-reinterpret-cast)
      const auto& s = reinterpret_cast<const TraderParamsSignal&>(sig);

      const J n = static_cast<J>(s.count);
      K kKeys = ktn(KS, n);
      K kVals = ktn(KF, n);

      for (J i = 0; i < n; ++i)
      {
        kS(kKeys)[i] = ss(const_cast<S>(s.keys[i].str)); // NOLINT(cppcoreguidelines-pro-type-const-cast)
        kF(kVals)[i] = static_cast<F>(s.values[i]);
      }

      buffer.addDict(kKeys, kVals);
      return true;
    }

    REGISTER_KDB_TRAITS(TraderParamsSignal, defineKdbSchema, writeSignal);
  } // namespace

} // namespace muse2::comp
