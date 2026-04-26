#pragma once

#include <condition_variable>
#include <cstddef>
#include <cstdint>
#include <string>
#include <type_traits>
#include <unordered_set>
#include <string_view>
#include <vector>

namespace muse2::util
{
	//------------------------------------------------------------------------------------------------------------------//

	inline uint32_t fastLog2RoundUp(uint32_t n)
	{
		return 8 * sizeof(n) - __builtin_clz(n) - ((__builtin_popcount(n) == 1) ? 1 : 0);
	}

	//------------------------------------------------------------------------------------------------------------------//

	template <typename T>
	T align(T n, std::size_t align)
	{
		if (n % align)
			n = (n / align + 1) * align;

		return n;
	}

	//------------------------------------------------------------------------------------------------------------------//

	template <std::size_t S, typename T>
	constexpr inline std::size_t arraySize(T (&)[S])
	{
		return S;
	}

	//------------------------------------------------------------------------------------------------------------------//

	template <typename E>
	constexpr auto toUnderlying(E e) noexcept
	{
		static_assert(std::is_enum_v<E>);
		return static_cast<std::underlying_type_t<E>>(e);
	}

	//------------------------------------------------------------------------------------------------------------------//

	class Sleep
	{
	public:
		template <typename Rep, typename Period, typename Predicate>
		bool sleepFor(const std::chrono::duration<Rep, Period>& duration, Predicate pred)
		{
			std::unique_lock<std::mutex> lock(m_mutex);
			return m_cv.wait_for(lock, duration, pred);
		}

		template <typename Clock, typename Duration, typename Predicate>
		bool sleepUntil(const std::chrono::time_point<Clock, Duration>& timeoutTime, Predicate pred)
		{
			std::unique_lock<std::mutex> lock(m_mutex);
			return m_cv.wait_until(lock, timeoutTime, pred);
		}

		void interrupt() { m_cv.notify_one(); }

	private:
		std::condition_variable m_cv;
		std::mutex m_mutex;
	};

	//------------------------------------------------------------------------------------------------------------------//

	template <typename TCont>
	std::vector<typename TCont::value_type> removeDuplicates(TCont& cont)
	{
		std::unordered_set<typename TCont::value_type> set(cont.size());
		std::vector<typename TCont::value_type> dupl;
		dupl.reserve(cont.size());

		auto itr = cont.begin();

		while (itr != cont.end())
		{
			if (set.insert(*itr).second)
			{
				++itr;
			}
			else
			{
				dupl.push_back(*itr);
				itr = cont.erase(itr);
			}
		}

		return dupl;
	}

	//------------------------------------------------------------------------------------------------------------------//

	template <class... Ts>
	struct Overloaded : Ts... // NOLINT(fuchsia-trailing-return, fuchsia-multiple-inheritance)
	{
		using Ts::operator()...;
	};
	template <class... Ts>
	Overloaded(Ts...)->Overloaded<Ts...>; // NOLINT(fuchsia-trailing-return)

	//------------------------------------------------------------------------------------------------------------------//

	// Parse a delimited symbol list such as "ETHUSDT,BTCUSDT" into uppercase tokens.
	// Delimiters: comma, semicolon, and whitespace.
	std::vector<std::string> parseSymbolList(std::string_view csv);

	template <typename>
	inline constexpr bool ALWAYS_FALSE_V = false;

	//------------------------------------------------------------------------------------------------------------------//

	template <typename T, typename = void>
	struct IsIterable : std::false_type
	{};

	template <typename T>
	struct IsIterable<T,
			std::void_t<decltype(std::begin(std::declval<const T&>())), decltype(std::end(std::declval<const T&>()))>>
		: std::true_type
	{};

	template <typename T, typename Sep, typename Transformer>
	struct InLinePrinter
	{
		InLinePrinter(const T& cont, const Sep& sep, const Transformer& transformer) : cont(cont), sep(sep), tr(transformer)
		{}

		void print(std::ostream& out) const
		{
			auto it = std::begin(cont);
			auto itEnd = std::end(cont);
			if (it != itEnd)
			{
				tr(out, *it);
				for (++it; it != itEnd; ++it)
				{
					out << sep;
					tr(out, *it);
				}
			}
		}

		const T& cont;
		const Sep& sep;
		Transformer tr;
	};

	template <typename T, typename Sep>
	struct InLinePrinter<T, Sep, void>
	{
		InLinePrinter(const T& cont, const Sep& sep) : cont(cont), sep(sep) {}

		void print(std::ostream& out) const
		{
			auto it = std::begin(cont);
			auto itEnd = std::end(cont);
			if (it != itEnd)
			{
				out << *it;
				for (++it; it != itEnd; ++it)
				{
					out << sep << *it;
				}
			}
		}

		const T& cont;
		const Sep& sep;
	};

	/**
	 * Inline container printer
	 *
	 * Using:
	 * std::list<int> l;
	 * std::cout << inLine(l, ", ") << std::endl;
	 */
	template <typename T, typename Sep>
	std::enable_if_t<IsIterable<T>::value, InLinePrinter<T, Sep, void>> inLine(const T& cont, const Sep& sep)
	{
		return InLinePrinter<T, Sep, void>(cont, sep);
	}

	/**
	 * Inline container printer with element transformer
	 *
	 * Using:
	 * std::map<int, std::string> l;
	 * std::cout << inLine(l, ", ", [](auto& out, auto& val){ out << val.second.size(); }) << std::endl;
	 */
	template <typename T, typename Sep, typename Transformer>
	std::enable_if_t<IsIterable<T>::value, InLinePrinter<T, Sep, Transformer>> inLine(
			const T& cont, const Sep& sep, const Transformer& transformer)
	{
		return InLinePrinter<T, Sep, Transformer>(cont, sep, transformer);
	}

	template <typename T, typename Sep, typename Transformer>
	std::ostream& operator<<(std::ostream& out, const InLinePrinter<T, Sep, Transformer>& printer)
	{
		printer.print(out);
		return out;
	}

	template <typename T, typename Sep>
	std::ostream& operator<<(std::ostream& out, const InLinePrinter<T, Sep, void>& printer)
	{
		printer.print(out);
		return out;
	}

} // end namespace muse2::util
