#pragma once
// AHC Visualizer: public recording API, followed by private terminal/UI code.
#include <algorithm>
#include <array>
#include <atomic>
#include <charconv>
#include <chrono>
#include <cmath>
#include <concepts>
#include <csignal>
#include <cstddef>
#include <cstdint>
#include <filesystem>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <iterator>
#include <limits>
#include <locale>
#include <map>
#include <memory>
#include <optional>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <tuple>
#include <type_traits>
#include <typeindex>
#include <utility>
#include <variant>
#include <vector>
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#ifndef WIN32_LEAN_AND_MEAN
#define WIN32_LEAN_AND_MEAN
#endif
#ifndef NOGDI
#define NOGDI
#endif
// shellapi.h depends on declarations from windows.h; preserve this order.
// clang-format off
#include <windows.h>
#include <shellapi.h>
// clang-format on
#else
#include <cerrno>
#include <poll.h>
#include <sys/ioctl.h>
#include <termios.h>
#include <unistd.h>
#endif

namespace ahcvis {
namespace detail {
struct MemoryLimit : std::runtime_error {
    using std::runtime_error::runtime_error;
};
inline std::size_t product(std::size_t a, std::size_t b) {
    if (b && a > std::numeric_limits<std::size_t>::max() / b)
        throw MemoryLimit("size overflow");
    return a * b;
}
inline std::size_t sum_bytes(std::size_t a, std::size_t b) {
    if (a > std::numeric_limits<std::size_t>::max() - b)
        throw MemoryLimit("size overflow");
    return a + b;
}
template <class T> struct DynamicBytes {
    static std::size_t get(const T &) { return 0; }
};
template <class T> struct DynamicBytes<const T> : DynamicBytes<T> {};
template <class C, class Traits, class A> struct DynamicBytes<std::basic_string<C, Traits, A>> {
    static std::size_t get(const std::basic_string<C, Traits, A> &v) {
        return product(sum_bytes(v.capacity(), 1), sizeof(C)); // Conservatively includes SSO.
    }
};
template <class T, class A> struct DynamicBytes<std::vector<T, A>> {
    static std::size_t get(const std::vector<T, A> &v) {
        std::size_t n = product(v.capacity(), sizeof(T));
        if constexpr (std::is_same_v<T, bool>)
            n = v.capacity() / 8 + (v.capacity() % 8 != 0 ? 1 : 0);
        for (const auto &x : v)
            n = sum_bytes(n, DynamicBytes<T>::get(x));
        return n;
    }
};
template <class T, std::size_t N> struct DynamicBytes<std::array<T, N>> {
    static std::size_t get(const std::array<T, N> &v) {
        std::size_t n = 0;
        for (const auto &x : v)
            n = sum_bytes(n, DynamicBytes<T>::get(x));
        return n;
    }
};
template <class T> struct DynamicBytes<std::optional<T>> {
    static std::size_t get(const std::optional<T> &v) { return v ? DynamicBytes<T>::get(*v) : 0; }
};
template <class... T> struct DynamicBytes<std::tuple<T...>> {
    static std::size_t get(const std::tuple<T...> &v) {
        std::size_t n = 0;
        std::apply(
            [&](const auto &...x) {
                ((n = sum_bytes(n, DynamicBytes<std::remove_cvref_t<decltype(x)>>::get(x))), ...);
            },
            v);
        return n;
    }
};
template <class A, class B> struct DynamicBytes<std::pair<A, B>> {
    static std::size_t get(const std::pair<A, B> &v) {
        return sum_bytes(DynamicBytes<A>::get(v.first), DynamicBytes<B>::get(v.second));
    }
};
} // namespace detail
// Extra owned storage only; sizeof(T) is accounted for separately by the recorder.
template <class T> std::size_t dynamic_bytes(const T &v) {
    return detail::DynamicBytes<std::remove_cvref_t<T>>::get(v);
}
struct MetricId {
    std::size_t value;
};
struct StaticMetricId {
    std::size_t value;
};
struct GridId {
    std::size_t value;
};
enum class TimelineKind { Finite, Windowed };
using Value = std::variant<std::monostate, std::int64_t, std::uint64_t, double, bool>;
template <class T> Value value_of(T v) {
    if constexpr (std::is_same_v<T, Value>)
        return v;
    else if constexpr (std::is_same_v<T, bool>)
        return v;
    else if constexpr (std::is_integral_v<T> && std::is_signed_v<T>)
        return static_cast<std::int64_t>(v);
    else if constexpr (std::is_integral_v<T>)
        return static_cast<std::uint64_t>(v);
    else if constexpr (std::is_floating_point_v<T>)
        return static_cast<double>(v);
    else {
        static_assert(std::is_arithmetic_v<T>, "scalar must be numeric or bool");
    }
}
struct MetricFormat {
    enum class Kind { Auto, Integer, Fixed, Scientific };
    Kind kind = Kind::Auto;
    int digits = 3;
    static MetricFormat integer() { return {Kind::Integer, 0}; }
    static MetricFormat fixed(int n = 3) { return {Kind::Fixed, n}; }
    static MetricFormat scientific(int n = 3) { return {Kind::Scientific, n}; }
};
struct Style {
    int foreground = -1;
    int background = -1;
    bool operator==(const Style &) const = default;
};
namespace detail {
struct CellCallbacks {
    std::type_index type{typeid(void)};
    std::function<std::string(const void *, std::size_t, std::size_t)> formatter;
    std::function<Value(const void *)> color_value;
    std::function<std::size_t(const void *)> extra_bytes;
    template <class T> void bind() {
        static_assert(std::is_same_v<T, std::remove_cvref_t<T>> && !std::is_pointer_v<T> &&
                          !std::is_arithmetic_v<T> && std::is_copy_constructible_v<T>,
                      "cell type must be a copyable non-numeric value type (not a pointer/reference)");
        if (type != typeid(void) && type != typeid(T))
            throw std::invalid_argument("cell callback types differ");
        type = typeid(T);
    }
    template <class F> static void require_callback(const F &fn) {
        if constexpr (std::is_pointer_v<F>) {
            if (fn == nullptr)
                throw std::invalid_argument("empty cell callback");
        } else if constexpr (requires { fn.operator bool(); }) {
            if (!fn.operator bool())
                throw std::invalid_argument("empty cell callback");
        }
    }
};
} // namespace detail
namespace detail {
template <class T>
using SignedStorage =
    std::conditional_t<sizeof(T) == 1, std::int8_t,
                       std::conditional_t<sizeof(T) == 2, std::int16_t,
                                          std::conditional_t<sizeof(T) == 4, std::int32_t, std::int64_t>>>;
template <class T>
using UnsignedStorage =
    std::conditional_t<sizeof(T) == 1, std::uint8_t,
                       std::conditional_t<sizeof(T) == 2, std::uint16_t,
                                          std::conditional_t<sizeof(T) == 4, std::uint32_t, std::uint64_t>>>;
template <class T>
using Stored = std::conditional_t<
    std::is_same_v<T, char> || std::is_same_v<T, char32_t>, T,
    std::conditional_t<std::is_floating_point_v<T>, double,
                       std::conditional_t<std::is_signed_v<T>, SignedStorage<T>, UnsignedStorage<T>>>>;

template <class T> struct IsOptional : std::false_type {};
template <class T> struct IsOptional<std::optional<T>> : std::true_type {};
template <class T> Value summary_value_of(const T &v) {
    if constexpr (IsOptional<T>::value)
        return v ? summary_value_of(*v) : Value{};
    else
        return value_of(v);
}
template <class T> bool summary_present(const T &v) {
    if constexpr (IsOptional<T>::value)
        return v.has_value() && summary_present(*v);
    else {
        static_cast<void>(v);
        return true;
    }
}
template <class T> Value default_summary_value(const T &v, bool counting) {
    if constexpr (IsOptional<T>::value)
        return v ? default_summary_value(*v, counting) : Value{};
    else if constexpr (std::is_arithmetic_v<T> && !std::is_same_v<T, char> && !std::is_same_v<T, char32_t>)
        return value_of(v);
    else {
        if (counting)
            return std::uint64_t{1};
        throw std::invalid_argument("numeric summary requires numeric cells or a typed extractor");
    }
}
} // namespace detail
struct Summary {
    enum class Kind { Sum, Mean, Min, Max, Count, CountIf };
    Kind kind;
    std::string label;
    std::optional<MetricFormat> format;
    std::type_index detail_type{typeid(void)};
    std::function<Value(const void *, std::size_t, std::size_t)> detail_extract;

  private:
    Summary(Kind k, std::string name, std::optional<MetricFormat> f)
        : kind(k), label(std::move(name)), format(f) {
        if (label.empty()) {
            constexpr std::array<const char *, 6> names{"sum", "mean", "min", "max", "count", "count_if"};
            label = names[static_cast<std::size_t>(k)];
        }
    }
    template <Kind K, class T, class F>
    static Summary typed(std::string name, F fn, std::optional<MetricFormat> f) {
        static_assert(std::is_same_v<T, std::remove_cvref_t<T>> && !std::is_pointer_v<T>,
                      "summary cell type must be a value type");
        detail::CellCallbacks::require_callback(fn);
        // Arithmetic grids use their canonical stored type (also for long/bool).
        using U = std::conditional_t<std::is_arithmetic_v<T>, detail::Stored<T>, T>;
        Summary result(K, std::move(name), f);
        result.detail_type = typeid(U);
        result.detail_extract = [fn = std::move(fn)](const void *p, std::size_t row, std::size_t col) {
            const auto invoke = [&](const T &cell) -> Value {
                const auto call = [&]() -> decltype(auto) {
                    if constexpr (std::is_invocable_v<const F &, const T &, std::size_t, std::size_t>)
                        return std::invoke(fn, cell, row, col);
                    else {
                        static_assert(std::is_invocable_v<const F &, const T &>,
                                      "summary extractor takes const T& and optionally row,col");
                        return std::invoke(fn, cell);
                    }
                };
                if constexpr (K == Kind::CountIf) {
                    static_assert(std::is_same_v<std::remove_cvref_t<decltype(call())>, bool>,
                                  "count_if predicate must return bool");
                    return call();
                } else
                    return detail::summary_value_of(call());
            };
            if constexpr (std::is_same_v<U, T>)
                return invoke(*static_cast<const U *>(p));
            else
                return invoke(static_cast<T>(*static_cast<const U *>(p)));
        };
        return result;
    }

  public:
    static Summary sum(std::string label = {}, std::optional<MetricFormat> f = {}) {
        return {Kind::Sum, std::move(label), f};
    }
    static Summary mean(std::string label = {}, std::optional<MetricFormat> f = {}) {
        return {Kind::Mean, std::move(label), f};
    }
    static Summary min(std::string label = {}, std::optional<MetricFormat> f = {}) {
        return {Kind::Min, std::move(label), f};
    }
    static Summary max(std::string label = {}, std::optional<MetricFormat> f = {}) {
        return {Kind::Max, std::move(label), f};
    }
    static Summary count(std::string label = {}, std::optional<MetricFormat> f = {}) {
        return {Kind::Count, std::move(label), f};
    }
    template <class T, class F>
    static Summary sum(std::string label, F fn, std::optional<MetricFormat> f = {}) {
        return typed<Kind::Sum, T>(std::move(label), std::move(fn), f);
    }
    template <class T, class F>
    static Summary mean(std::string label, F fn, std::optional<MetricFormat> f = {}) {
        return typed<Kind::Mean, T>(std::move(label), std::move(fn), f);
    }
    template <class T, class F>
    static Summary min(std::string label, F fn, std::optional<MetricFormat> f = {}) {
        return typed<Kind::Min, T>(std::move(label), std::move(fn), f);
    }
    template <class T, class F>
    static Summary max(std::string label, F fn, std::optional<MetricFormat> f = {}) {
        return typed<Kind::Max, T>(std::move(label), std::move(fn), f);
    }
    template <class T, class F>
    static Summary count(std::string label, F fn, std::optional<MetricFormat> f = {}) {
        return typed<Kind::Count, T>(std::move(label), std::move(fn), f);
    }
    template <class T, class F>
    static Summary count_if(std::string label, F fn, std::optional<MetricFormat> f = {}) {
        return typed<Kind::CountIf, T>(std::move(label), std::move(fn), f);
    }
};

struct GridOptions {
    int cell_width = 0, cell_height = 1;
    bool lines = false, coordinates = true;
    bool reverse_rows = false; // Store board[y][x]; display y increasing upwards.
    std::vector<Summary> row_summaries, col_summaries;
    int row_summary_width = 10;
    bool summaries_in_cards = false;
    MetricFormat format;
    bool heatmap = false, zero_center = false;
    std::optional<std::pair<double, double>> range;
    std::map<std::int64_t, Style> palette;
    std::function<std::string(Value, std::size_t, std::size_t)> formatter;
    detail::CellCallbacks detail_cells; // Set through the typed functions below.
    template <class T, class F> void set_cell_formatter(F fn) {
        detail::CellCallbacks::require_callback(fn);
        detail_cells.bind<T>();
        detail_cells.formatter = [fn = std::move(fn)](const void *p, std::size_t r, std::size_t c) {
            const auto &cell = *static_cast<const T *>(p);
            if constexpr (std::is_invocable_r_v<std::string, const F &, const T &, std::size_t, std::size_t>)
                return std::string(std::invoke(fn, cell, r, c));
            else {
                static_assert(
                    std::is_invocable_r_v<std::string, const F &, const T &>,
                    "cell formatter must return a string and accept const T& (plus optional row,col)");
                return std::string(std::invoke(fn, cell));
            }
        };
    }
    template <class T, class F> void set_cell_color_value(F fn) {
        detail::CellCallbacks::require_callback(fn);
        detail_cells.bind<T>();
        detail_cells.color_value = [fn = std::move(fn)](const void *p) {
            return value_of(std::invoke(fn, *static_cast<const T *>(p)));
        };
    }
    template <class T, class F> void set_cell_extra_bytes(F fn) {
        detail::CellCallbacks::require_callback(fn);
        detail_cells.bind<T>();
        detail_cells.extra_bytes = [fn = std::move(fn)](const void *p) -> std::size_t {
            return std::invoke(fn, *static_cast<const T *>(p));
        };
    }
};
struct AppConfig {
    struct Metric {
        std::string label;
        MetricFormat format;
        bool show_in_list = true;
    };
    struct ScoreOptions {
        bool larger_is_better = true;
        MetricFormat format;
    } score_options;
    std::vector<Metric> metrics, static_metrics;
    GridOptions grid_defaults;
    std::size_t page_step = 10, memory_mib = 2048, save_every = 1;
    int width = 0, height = 0, fps = 10;
    int ambiguous_width = 1; // Terminal columns for supported East Asian Ambiguous symbols: 1 or 2.
    MetricId metric(std::string label = {}, MetricFormat format = {}, bool show_in_list = true) {
        if (format.digits < 0 || format.digits > 18)
            throw std::invalid_argument("digits must be 0..18");
        if (label.empty())
            label = "v" + std::to_string(metrics.size() + 1);
        metrics.push_back({std::move(label), format, show_in_list});
        return {metrics.size() - 1};
    }
    StaticMetricId static_metric(std::string label = {}, MetricFormat format = {}, bool show_in_list = true) {
        if (format.digits < 0 || format.digits > 18)
            throw std::invalid_argument("digits must be 0..18");
        if (label.empty())
            label = "p" + std::to_string(static_metrics.size() + 1);
        static_metrics.push_back({std::move(label), format, show_in_list});
        return {static_metrics.size() - 1};
    }
};
struct Evaluation {
    enum class Validity { Unknown, Valid, Invalid } validity = Validity::Unknown;
    Value score;
    std::string message;
    template <class T> static Evaluation valid(T score) { return {Validity::Valid, value_of(score), {}}; }
    static Evaluation invalid(std::string message, Value score = {}) {
        return {Validity::Invalid, score, std::move(message)};
    }
    static Evaluation unknown() { return {}; }
};
inline std::string read_all(std::istream &in) {
    std::string text;
    std::array<char, 8192> chunk{};
    while (in.read(chunk.data(), static_cast<std::streamsize>(chunk.size())) || in.gcount())
        text.append(chunk.data(), static_cast<std::size_t>(in.gcount()));
    if (in.bad() || !in.eof())
        throw std::runtime_error("file read failed");
    return text;
}
// A row view borrows only until frame.grid returns. No reference is kept.
struct GridView {
    template <class T> struct View {
        std::span<const T> data;
        std::size_t height, width;
        std::size_t size() const { return height; }
        std::span<const T> operator[](std::size_t r) const { return data.subspan(r * width, width); }
    };
    template <class R> static auto row(const R &r) { return from(r, 1, std::size(r)); }
    template <class T, std::size_t Extent>
    static View<std::remove_const_t<T>> from(std::span<T, Extent> data, std::size_t h, std::size_t w) {
        if (h == 0 || w == 0 || h > data.size() / w || h * w != data.size())
            throw std::invalid_argument("invalid GridView shape");
        return {data, h, w};
    }
    template <class R> static auto from(const R &data, std::size_t h, std::size_t w) {
        return from(std::span(std::data(data), std::size(data)), h, w);
    }
};
// The returned grids own their cells. Missing cells are nullopt, distinct from zero.
enum class Align { Begin, End };
template <class Rows>
auto padded_rows(const Rows &rows, std::size_t height, std::size_t width, Align align = Align::Begin) {
    using T = std::remove_cvref_t<decltype(*std::cbegin(rows[0]))>;
    if (!height || !width || std::size(rows) > height)
        throw std::invalid_argument("invalid padded_rows dimensions");
    detail::product(height, width);
    std::vector<std::vector<std::optional<T>>> result(height, std::vector<std::optional<T>>(width));
    for (std::size_t r = 0; r < std::size(rows); ++r) {
        if (std::size(rows[r]) > width)
            throw std::invalid_argument("padded row exceeds width");
        const auto offset = align == Align::End ? width - std::size(rows[r]) : 0;
        for (std::size_t c = 0; c < std::size(rows[r]); ++c)
            result[r][offset + c] = rows[r][c];
    }
    return result;
}
template <class Columns>
auto padded_columns(const Columns &columns, std::size_t height, std::size_t width, Align align = Align::End,
                    bool bottom_first = true) {
    using T = std::remove_cvref_t<decltype(*std::cbegin(columns[0]))>;
    if (!height || !width || std::size(columns) > width)
        throw std::invalid_argument("invalid padded_columns dimensions");
    detail::product(height, width);
    std::vector<std::vector<std::optional<T>>> result(height, std::vector<std::optional<T>>(width));
    for (std::size_t c = 0; c < std::size(columns); ++c) {
        const auto n = std::size(columns[c]);
        if (n > height)
            throw std::invalid_argument("padded column exceeds height");
        const auto offset = align == Align::End ? height - n : 0;
        for (std::size_t r = 0; r < n; ++r)
            result[offset + r][c] = columns[c][bottom_first ? n - 1 - r : r];
    }
    return result;
}
template <class T, class Formatter> GridOptions padded_options(Formatter formatter) {
    detail::CellCallbacks::require_callback(formatter);
    GridOptions options;
    options.set_cell_formatter<std::optional<T>>([formatter](const std::optional<T> &v) {
        return v ? std::string(std::invoke(formatter, *v)) : std::string{};
    });
    if constexpr (std::is_arithmetic_v<T>)
        options.set_cell_color_value<std::optional<T>>(
            [](const auto &v) { return v ? value_of(*v) : Value{}; });
    options.set_cell_extra_bytes<std::optional<T>>([](const auto &v) { return v ? dynamic_bytes(*v) : 0; });
    return options;
}
struct CellPosition {
    std::size_t row, col;
};
struct Coordinates {
    std::size_t height, width;
    int base = 0;
    CellPosition row_col(std::int64_t row, std::int64_t col) const {
        if (base != 0 && base != 1)
            throw std::invalid_argument("coordinate base must be 0 or 1");
        if (row < base || col < base || static_cast<std::uint64_t>(row - base) >= height ||
            static_cast<std::uint64_t>(col - base) >= width)
            throw std::out_of_range("coordinate outside grid");
        return {static_cast<std::size_t>(row - base), static_cast<std::size_t>(col - base)};
    }
    CellPosition xy(std::int64_t x, std::int64_t y) const { return row_col(y, x); }
};
struct FrameInfo {
    std::optional<std::int64_t> turn;
    std::string phase, event;
    bool final = false;
};
struct WallGrid {
    std::size_t height = 0, width = 0;
    std::vector<std::uint8_t> down, right;
    bool outer = true;
    void validate() const {
        if (!height || !width || down.size() != detail::product(height - 1, width) ||
            right.size() != detail::product(height, width - 1))
            throw std::invalid_argument("invalid WallGrid dimensions/storage");
        for (const auto *values : {&down, &right})
            if (std::any_of(values->begin(), values->end(), [](auto v) { return v > 1; }))
                throw std::invalid_argument("walls must be 0 or 1");
    }
    template <class T> static bool wall(T v) {
        if constexpr (std::is_same_v<T, char> || std::is_same_v<T, char32_t>) {
            if (v != '0' && v != '1')
                throw std::invalid_argument("walls must be '0' or '1'");
            return v == '1';
        } else {
            if (v != 0 && v != 1)
                throw std::invalid_argument("walls must be 0 or 1");
            return v != 0;
        }
    }
    template <class D, class R> static WallGrid from_down_right(const D &d, const R &r) {
        WallGrid result;
        result.height = std::size(r);
        if (!result.height)
            throw std::invalid_argument("wall height is zero");
        result.width = std::size(r[0]) + 1;
        if (std::size(d) + 1 != result.height)
            throw std::invalid_argument("down wall height mismatch");
        for (const auto &row : d) {
            if (std::size(row) != result.width)
                throw std::invalid_argument("down wall width mismatch");
            for (auto v : row)
                result.down.push_back(static_cast<std::uint8_t>(wall(v)));
        }
        for (const auto &row : r) {
            if (std::size(row) + 1 != result.width)
                throw std::invalid_argument("right wall width mismatch");
            for (auto v : row)
                result.right.push_back(static_cast<std::uint8_t>(wall(v)));
        }
        return result;
    }
    WallGrid operator|(const WallGrid &b) const {
        validate();
        b.validate();
        if (height != b.height || width != b.width)
            throw std::invalid_argument("wall shape mismatch");
        WallGrid a = *this;
        for (std::size_t i = 0; i < down.size(); ++i)
            a.down[i] |= b.down[i];
        for (std::size_t i = 0; i < right.size(); ++i)
            a.right[i] |= b.right[i];
        a.outer = outer || b.outer;
        return a;
    }
};
namespace detail {
#ifdef _WIN32
inline std::atomic_bool interrupted = false;
#else
inline volatile std::sig_atomic_t interrupted = 0;
#endif
inline void signal_handler(int) { interrupted = 1; }
struct Cancelled {};
class HeadlessInterrupt {
    using Handler = void (*)(int);
    Handler previous_ = SIG_DFL;
    bool active_;

  public:
    explicit HeadlessInterrupt(bool active) : active_(active) {
        if (active_) {
            previous_ = std::signal(SIGINT, signal_handler);
            if (previous_ == SIG_ERR)
                throw std::runtime_error("cannot install interrupt handler");
        }
    }
    HeadlessInterrupt(const HeadlessInterrupt &) = delete;
    HeadlessInterrupt &operator=(const HeadlessInterrupt &) = delete;
    ~HeadlessInterrupt() {
        if (active_)
            std::signal(SIGINT, previous_);
    }
};
struct Rejected : std::runtime_error {
    using std::runtime_error::runtime_error;
};
struct Budget {
    std::size_t used = 0, limit;
    void check(std::size_t n) const {
        if (n > limit || used > limit - n)
            throw MemoryLimit("memory budget: used=" + std::to_string(used) +
                              " additional=" + std::to_string(n) + " limit=" + std::to_string(limit));
    }
    void add(std::size_t n) {
        check(n);
        used += n;
    }
};
inline bool missing(Value v) { return v.index() == 0 || (v.index() == 3 && std::isnan(std::get<double>(v))); }
inline double number(Value v) {
    return std::visit(
        [](auto x) -> double {
            if constexpr (std::is_same_v<decltype(x), std::monostate>)
                return std::numeric_limits<double>::quiet_NaN();
            else
                return static_cast<double>(x);
        },
        v);
}
inline bool is_int(Value v) { return v.index() == 1 || v.index() == 2 || v.index() == 4; }
// Compare mixed double/integer values without first rounding a 64-bit integer.
inline int compare_int_double(Value a, double b) {
    if (a.index() == 4)
        a = std::int64_t{std::get<bool>(a) ? 1 : 0};
    if (a.index() == 1) {
        auto x = std::get<std::int64_t>(a);
        if (b < -0x1p63)
            return 1;
        if (b >= 0x1p63)
            return -1;
        auto y = static_cast<std::int64_t>(b);
        if (x != y)
            return x < y ? -1 : 1;
        double whole = 0;
        const double fraction = std::modf(b, &whole);
        return fraction > 0 ? -1 : fraction < 0 ? 1 : 0;
    }
    auto x = std::get<std::uint64_t>(a);
    if (b < 0)
        return 1;
    if (b >= 0x1p64)
        return -1;
    auto y = static_cast<std::uint64_t>(b);
    if (x != y)
        return x < y ? -1 : 1;
    double whole = 0;
    return std::modf(b, &whole) > 0 ? -1 : 0;
}
inline int compare(Value a, Value b) {
    if (missing(a) || missing(b))
        return missing(a) == missing(b) ? 0 : missing(a) ? 1 : -1;
    if (is_int(a) && b.index() == 3)
        return compare_int_double(a, std::get<double>(b));
    if (a.index() == 3 && is_int(b))
        return -compare_int_double(b, std::get<double>(a));
    if (a.index() == 3) {
        double x = number(a), y = number(b);
        return x < y ? -1 : x > y ? 1 : 0;
    }
    if (a.index() == 4)
        a = std::int64_t{std::get<bool>(a) ? 1 : 0};
    if (b.index() == 4)
        b = std::int64_t{std::get<bool>(b) ? 1 : 0};
    if (a.index() == 1 && std::get<std::int64_t>(a) < 0) {
        if (b.index() != 1)
            return -1;
        auto x = std::get<std::int64_t>(a), y = std::get<std::int64_t>(b);
        return x < y ? -1 : x > y ? 1 : 0;
    }
    if (b.index() == 1 && std::get<std::int64_t>(b) < 0)
        return 1;
    const auto u = [](Value v) {
        return v.index() == 1 ? static_cast<std::uint64_t>(std::get<std::int64_t>(v))
                              : std::get<std::uint64_t>(v);
    };
    auto x = u(a), y = u(b);
    return x < y ? -1 : x > y ? 1 : 0;
}
inline std::string ascii(std::string_view s) {
    constexpr char hex[] = "0123456789ABCDEF";
    std::string out;
    for (char raw : s) {
        const auto c = static_cast<unsigned char>(raw);
        if (c >= 32 && c < 127)
            out += static_cast<char>(c);
        else {
            out += "\\x";
            out += hex[c >> 4];
            out += hex[c & 15];
        }
    }
    return out;
}
// Display policy is scoped to one run; nested calls restore it and other threads are independent.
inline thread_local int ambiguous_columns = 1;
class TextWidthScope {
    int previous_;

  public:
    explicit TextWidthScope(int columns) : previous_(ambiguous_columns) {
        if (columns != 1 && columns != 2)
            throw std::invalid_argument("ambiguous width must be 1 or 2");
        ambiguous_columns = columns;
    }
    TextWidthScope(const TextWidthScope &) = delete;
    TextWidthScope &operator=(const TextWidthScope &) = delete;
    ~TextWidthScope() { ambiguous_columns = previous_; }
};
// Unicode 15.0: Japanese W/F characters plus a bounded repertoire of text symbols.
// Combining marks, variation selectors and default-emoji glyphs stay in U+ notation.
inline int glyph_columns(char32_t c) {
    if ((c >= 0x20 && c <= 0x7E) || (c >= 0xFF61 && c <= 0xFF9F))
        return 1;
    constexpr std::pair<char32_t, char32_t> wide[] = {
        {0x3000, 0x3029},   {0x3030, 0x303E},   {0x3041, 0x3096},   {0x309B, 0x30FF},   {0x31F0, 0x31FF},
        {0x3200, 0x321E},   {0x3220, 0x3247},   {0x3250, 0x33FF},   {0x3400, 0x4DBF},   {0x4E00, 0x9FFF},
        {0xF900, 0xFA6D},   {0xFA70, 0xFAD9},   {0xFF01, 0xFF60},   {0xFFE0, 0xFFE6},   {0x20000, 0x2A6DF},
        {0x2A700, 0x2B739}, {0x2B740, 0x2B81D}, {0x2B820, 0x2CEA1}, {0x2CEB0, 0x2EBE0}, {0x2F800, 0x2FA1D},
        {0x30000, 0x3134A}};
    for (auto [first, last] : wide)
        if (c >= first && c <= last)
            return 2;
    constexpr std::pair<char32_t, char32_t> ambiguous[] = {
        {0x00A1, 0x00A1}, {0x00A4, 0x00A4}, {0x00A7, 0x00A8}, {0x00AA, 0x00AA}, {0x00AE, 0x00AE},
        {0x00B0, 0x00B4}, {0x00B6, 0x00BA}, {0x00BC, 0x00BF}, {0x00D7, 0x00D7}, {0x00F7, 0x00F7},
        {0x2010, 0x2010}, {0x2013, 0x2016}, {0x2018, 0x2019}, {0x201C, 0x201D}, {0x2020, 0x2022},
        {0x2024, 0x2027}, {0x2030, 0x2030}, {0x2032, 0x2033}, {0x2035, 0x2035}, {0x203B, 0x203B},
        {0x203E, 0x203E}, {0x2103, 0x2103}, {0x2105, 0x2105}, {0x2109, 0x2109}, {0x2113, 0x2113},
        {0x2116, 0x2116}, {0x2121, 0x2122}, {0x2126, 0x2126}, {0x212B, 0x212B}, {0x2153, 0x2154},
        {0x215B, 0x215E}, {0x2160, 0x216B}, {0x2170, 0x2179}, {0x2189, 0x2189}, {0x2190, 0x2199},
        {0x21B8, 0x21B9}, {0x21D2, 0x21D2}, {0x21D4, 0x21D4}, {0x21E7, 0x21E7}, {0x2200, 0x2200},
        {0x2202, 0x2203}, {0x2207, 0x2208}, {0x220B, 0x220B}, {0x220F, 0x220F}, {0x2211, 0x2211},
        {0x2215, 0x2215}, {0x221A, 0x221A}, {0x221D, 0x2220}, {0x2223, 0x2223}, {0x2225, 0x2225},
        {0x2227, 0x222C}, {0x222E, 0x222E}, {0x2234, 0x2237}, {0x223C, 0x223D}, {0x2248, 0x2248},
        {0x224C, 0x224C}, {0x2252, 0x2252}, {0x2260, 0x2261}, {0x2264, 0x2267}, {0x226A, 0x226B},
        {0x226E, 0x226F}, {0x2282, 0x2283}, {0x2286, 0x2287}, {0x2295, 0x2295}, {0x2299, 0x2299},
        {0x22A5, 0x22A5}, {0x22BF, 0x22BF}, {0x2460, 0x24E9}, {0x24EB, 0x254B}, {0x2550, 0x2573},
        {0x2580, 0x258F}, {0x2592, 0x2595}, {0x25A0, 0x25A1}, {0x25A3, 0x25A9}, {0x25B2, 0x25B3},
        {0x25B6, 0x25B7}, {0x25BC, 0x25BD}, {0x25C0, 0x25C1}, {0x25C6, 0x25C8}, {0x25CB, 0x25CB},
        {0x25CE, 0x25D1}, {0x25E2, 0x25E5}, {0x25EF, 0x25EF}, {0x2605, 0x2606}, {0x2660, 0x2661},
        {0x2663, 0x2665}, {0x2667, 0x266A}, {0x266C, 0x266D}, {0x266F, 0x266F}, {0x3248, 0x324F}};
    for (auto [first, last] : ambiguous)
        if (c >= first && c <= last)
            return ambiguous_columns;
    constexpr std::pair<char32_t, char32_t> symbols[] = {
        {0x00A1, 0x00AC}, {0x00AE, 0x00BF}, {0x00D7, 0x00D7}, {0x00F7, 0x00F7}, {0x2010, 0x2027},
        {0x2030, 0x203E}, {0x2100, 0x218B}, {0x2190, 0x22FF}, {0x2460, 0x24FF}, {0x2500, 0x25FC},
        {0x25FF, 0x25FF}, {0x2605, 0x2606}, {0x2660, 0x266F}, {0x2713, 0x2716}};
    for (auto [first, last] : symbols)
        if (c >= first && c <= last)
            return 1;
    return 0;
}
inline void append_utf8(std::string &out, char32_t c) {
    const auto byte = [&](char32_t v) { out += static_cast<char>(v); };
    if (c < 0x80)
        byte(c);
    else if (c < 0x800) {
        byte(0xC0 | (c >> 6));
        byte(0x80 | (c & 0x3F));
    } else if (c < 0x10000) {
        byte(0xE0 | (c >> 12));
        byte(0x80 | ((c >> 6) & 0x3F));
        byte(0x80 | (c & 0x3F));
    } else {
        byte(0xF0 | (c >> 18));
        byte(0x80 | ((c >> 12) & 0x3F));
        byte(0x80 | ((c >> 6) & 0x3F));
        byte(0x80 | (c & 0x3F));
    }
}
struct Utf8Char {
    char32_t value;
    std::size_t bytes;
    bool valid;
};
inline Utf8Char read_utf8(std::string_view s, std::size_t pos) {
    const auto first = static_cast<unsigned char>(s[pos]);
    if (first < 0x80)
        return {first, 1, true};
    const std::size_t count = first >= 0xC2 && first <= 0xDF   ? 2
                              : first >= 0xE0 && first <= 0xEF ? 3
                              : first >= 0xF0 && first <= 0xF4 ? 4
                                                               : 0;
    if (!count || s.size() - pos < count)
        return {first, 1, false};
    char32_t cp = first & (0x7FU >> count);
    for (std::size_t k = 1; k < count; ++k) {
        const auto b = static_cast<unsigned char>(s[pos + k]);
        if ((b & 0xC0) != 0x80)
            return {first, 1, false};
        cp = (cp << 6) | (b & 0x3F);
    }
    if ((count == 2 && cp < 0x80) || (count == 3 && cp < 0x800) || (count == 4 && cp < 0x10000) ||
        (cp >= 0xD800 && cp <= 0xDFFF) || cp > 0x10FFFF)
        return {first, 1, false};
    return {cp, count, true};
}
inline std::string codepoint(char32_t c) {
    if (glyph_columns(c)) {
        std::string out;
        append_utf8(out, c);
        return out;
    }
    std::ostringstream s;
    s << "U+" << std::hex << std::uppercase << static_cast<std::uint32_t>(c);
    return s.str();
}
// Never emit terminal controls, malformed UTF-8 or glyphs with an unspecified width.
inline std::string display_text(std::string_view s) {
    std::string out;
    for (std::size_t i = 0; i < s.size();) {
        const auto ch = read_utf8(s, i);
        if (!ch.valid || ch.value < 0x20 || ch.value == 0x7F)
            out += ascii(s.substr(i, ch.bytes));
        else
            out += codepoint(ch.value);
        i += ch.bytes;
    }
    return out;
}
// The following two helpers consume display_text output (only supported glyphs).
inline std::size_t text_columns(std::string_view text) {
    std::size_t columns = 0;
    for (std::size_t i = 0; i < text.size();) {
        const auto ch = read_utf8(text, i);
        columns += static_cast<std::size_t>(std::max(1, glyph_columns(ch.value)));
        i += ch.bytes;
    }
    return columns;
}
inline std::size_t prefix_bytes(std::string_view text, std::size_t columns) {
    std::size_t i = 0;
    while (i < text.size()) {
        const auto ch = read_utf8(text, i);
        const auto n = static_cast<std::size_t>(std::max(1, glyph_columns(ch.value)));
        if (n > columns)
            break;
        columns -= n;
        i += ch.bytes;
    }
    return i;
}
inline std::string clip_text(std::string_view text, int columns) {
    auto s = display_text(text);
    s.resize(prefix_bytes(s, static_cast<std::size_t>(std::max(0, columns))));
    return s;
}
inline std::string format(Value v, MetricFormat f = {}, int width = 0) {
    std::string text = std::visit(
        [&](auto x) -> std::string {
            using T = decltype(x);
            if constexpr (std::is_same_v<T, std::monostate>)
                return "-";
            else if constexpr (std::is_same_v<T, bool>)
                return x ? "true" : "false";
            else if constexpr (std::is_integral_v<T>)
                return std::to_string(x);
            else {
                if (std::isnan(x))
                    return "NaN";
                if (std::isinf(x))
                    return x < 0 ? "-Inf" : "+Inf";
                std::ostringstream s;
                s.imbue(std::locale::classic());
                s << std::setprecision(f.kind == MetricFormat::Kind::Integer ? 0 : f.digits);
                s << (f.kind == MetricFormat::Kind::Scientific ? std::scientific : std::fixed) << x;
                return s.str();
            }
        },
        v);
    if (width > 0 && text.size() > static_cast<std::size_t>(width) && !missing(v) &&
        !std::holds_alternative<bool>(v) && std::isfinite(number(v))) {
        // First shorten fixed decimal notation without changing its rounded value.
        if (text.find('.') != std::string::npos && text.find('e') == std::string::npos) {
            while (text.back() == '0')
                text.pop_back();
            if (text.back() == '.')
                text.pop_back();
        }
        if (text.size() > static_cast<std::size_t>(width)) {
            std::ostringstream s;
            s.imbue(std::locale::classic());
            s << std::scientific << std::setprecision(std::max(0, width - 7)) << number(v);
            text = s.str();
            if (text.size() > static_cast<std::size_t>(width)) {
                const auto e = text.find('e');
                if (e != std::string::npos) {
                    auto exponent = e + 1;
                    if (text[exponent] == '+')
                        text.erase(exponent, 1);
                    else if (text[exponent] == '-')
                        ++exponent;
                    while (exponent + 1 < text.size() && text[exponent] == '0')
                        text.erase(exponent, 1);
                }
                if (text.size() > static_cast<std::size_t>(width))
                    text = "~";
            }
        }
    }
    return text;
}
struct SummaryValue {
    Value value;
    bool overflow = false;
};
inline std::string summary_text(const SummaryValue &v, MetricFormat f, int width = 0) {
    return v.overflow ? "OVERFLOW" : format(v.value, f, width);
}
// Two unsigned limbs are enough for the sum of at most SIZE_MAX 64-bit cells.
// Keep positive/negative totals separately so cancellation never causes an early overflow.
struct WideSum {
    std::uint64_t high = 0, low = 0;
    void add(std::uint64_t n) {
        const auto old = low;
        low += n;
        high += low < old ? 1U : 0U;
    }
    int compare_to(const WideSum &b) const {
        return high != b.high ? (high < b.high ? -1 : 1) : low < b.low ? -1 : low > b.low ? 1 : 0;
    }
    WideSum minus(const WideSum &b) const { return {high - b.high - (low < b.low ? 1U : 0U), low - b.low}; }
    double real() const { return std::ldexp(static_cast<double>(high), 64) + static_cast<double>(low); }
};
class SummaryAccumulator {
    Summary::Kind kind_;
    std::uint64_t count_ = 0;
    Value extreme_;
    WideSum positive_, negative_;
    bool floating_ = false, positive_inf_ = false, negative_inf_ = false;
    double scale_ = 0, total_ = 0, correction_ = 0;
    void add_real(double n) {
        const auto magnitude = std::abs(n);
        if (magnitude > scale_) {
            const auto ratio = scale_ / magnitude;
            total_ *= ratio;
            correction_ *= ratio;
            scale_ = magnitude;
        }
        if (scale_ == 0.0)
            return;
        const auto normalized = n / scale_;
        const auto next = total_ + normalized;
        correction_ += std::abs(total_) >= std::abs(normalized) ? (total_ - next) + normalized
                                                                : (normalized - next) + total_;
        total_ = next;
    }

  public:
    explicit SummaryAccumulator(Summary::Kind kind) : kind_(kind) {}
    void add(Value value) {
        if (missing(value))
            return;
        if (kind_ == Summary::Kind::CountIf) {
            if (std::get<bool>(value))
                ++count_;
            return;
        }
        ++count_;
        if (kind_ == Summary::Kind::Count)
            return;
        if (kind_ == Summary::Kind::Min || kind_ == Summary::Kind::Max) {
            if (missing(extreme_) ||
                (kind_ == Summary::Kind::Min ? compare(value, extreme_) < 0 : compare(value, extreme_) > 0))
                extreme_ = value;
            return;
        }
        const auto n = number(value);
        if (std::isinf(n)) {
            (n < 0 ? negative_inf_ : positive_inf_) = true;
            return;
        }
        add_real(n);
        if (std::holds_alternative<double>(value))
            floating_ = true;
        else if (const auto *signed_value = std::get_if<std::int64_t>(&value)) {
            if (*signed_value < 0)
                negative_.add(static_cast<std::uint64_t>(-(*signed_value + 1)) + 1);
            else
                positive_.add(static_cast<std::uint64_t>(*signed_value));
        } else
            positive_.add(value.index() == 4 ? static_cast<std::uint64_t>(std::get<bool>(value))
                                             : std::get<std::uint64_t>(value));
    }
    SummaryValue result() const {
        if (kind_ == Summary::Kind::Count || kind_ == Summary::Kind::CountIf)
            return {count_};
        if (kind_ == Summary::Kind::Min || kind_ == Summary::Kind::Max)
            return {extreme_};
        if (!count_)
            return {kind_ == Summary::Kind::Sum ? Value{std::uint64_t{0}} : Value{}};
        if (positive_inf_ || negative_inf_) {
            const auto inf = std::numeric_limits<double>::infinity();
            return {positive_inf_ && negative_inf_ ? std::numeric_limits<double>::quiet_NaN()
                    : positive_inf_                ? inf
                                                   : -inf};
        }
        if (!floating_) {
            const bool negative = positive_.compare_to(negative_) < 0;
            const auto magnitude = negative ? negative_.minus(positive_) : positive_.minus(negative_);
            if (kind_ == Summary::Kind::Mean)
                return {(negative ? -magnitude.real() : magnitude.real()) / static_cast<double>(count_)};
            if (magnitude.high || (negative && magnitude.low > (std::uint64_t{1} << 63)))
                return {{}, true};
            if (!negative)
                return {magnitude.low};
            return {magnitude.low == (std::uint64_t{1} << 63) ? INT64_MIN
                                                              : -static_cast<std::int64_t>(magnitude.low)};
        }
        const auto normalized = total_ + correction_;
        const auto value = kind_ == Summary::Kind::Mean
                               ? std::clamp(normalized / static_cast<double>(count_), -1.0, 1.0) * scale_
                               : normalized * scale_;
        return std::isfinite(value) ? SummaryValue{value} : SummaryValue{{}, true};
    }
};

using Cells = std::variant<std::vector<std::int8_t>, std::vector<std::uint8_t>, std::vector<std::int16_t>,
                           std::vector<std::uint16_t>, std::vector<std::int32_t>, std::vector<std::uint32_t>,
                           std::vector<std::int64_t>, std::vector<std::uint64_t>, std::vector<double>,
                           std::vector<char>, std::vector<char32_t>>;
struct CompositeCells {
    virtual ~CompositeCells() = default;
    virtual const void *at(std::size_t i) const = 0;
    virtual std::type_index type() const = 0;
    virtual std::size_t bytes() const = 0;
    virtual bool present(std::size_t i) const = 0;
    virtual Value summary_value(std::size_t i, bool counting) const = 0;
};
template <class T> struct CompositeStorage final : CompositeCells {
    std::vector<T> values;
    std::size_t extra = 0;
    const void *at(std::size_t i) const override { return std::addressof(values.at(i)); }
    std::type_index type() const override { return typeid(T); }
    bool present(std::size_t i) const override { return summary_present(values.at(i)); }
    Value summary_value(std::size_t i, bool counting) const override {
        return default_summary_value(values.at(i), counting);
    }
    std::size_t bytes() const override {
        return sum_bytes(sum_bytes(sizeof(*this) + 2 * sizeof(void *), product(values.capacity(), sizeof(T))),
                         extra);
    }
};
struct Grid {
    std::size_t height = 0, width = 0;
    Cells cells;
    std::shared_ptr<const CompositeCells> composite;
    std::vector<SummaryValue> row_summaries, col_summaries;
    const void *cell_pointer(std::size_t i) const {
        if (composite)
            return composite->at(i);
        return std::visit([&](const auto &v) -> const void * { return std::addressof(v.at(i)); }, cells);
    }
    Value at(std::size_t r, std::size_t c) const {
        if (composite)
            return {}; // Composite values are accessed through their typed callbacks.
        return std::visit([&](const auto &v) { return value_of(v.at(r * width + c)); }, cells);
    }
    std::size_t bytes() const {
        const auto data =
            composite ? composite->bytes()
                      : std::visit(
                            [](const auto &v) {
                                return product(v.capacity(),
                                               sizeof(typename std::decay_t<decltype(v)>::value_type));
                            },
                            cells);
        return sum_bytes(data, product(sum_bytes(row_summaries.capacity(), col_summaries.capacity()),
                                       sizeof(SummaryValue)));
    }
    bool characters() const { return !composite && cells.index() >= 9; }
    char32_t character_at(std::size_t r, std::size_t c) const {
        if (const auto *v = std::get_if<std::vector<char>>(&cells))
            return static_cast<unsigned char>(v->at(r * width + c));
        return std::get<std::vector<char32_t>>(cells).at(r * width + c);
    }
    std::type_index type() const {
        if (composite)
            return composite->type();
        return std::visit(
            [](const auto &v) -> std::type_index {
                return typeid(typename std::decay_t<decltype(v)>::value_type);
            },
            cells);
    }
};
template <class T, class Bounds = T, class Board> Grid copy_grid(const Board &board, Budget &budget) {
    Grid g;
    g.height = std::size(board);
    if (!g.height)
        throw std::invalid_argument("grid height is zero");
    g.width = std::size(board[0]);
    if (!g.width)
        throw std::invalid_argument("grid width is zero");
    const auto count = product(g.height, g.width);
    budget.check(product(count, sizeof(T)));
    std::vector<T> data;
    data.reserve(count);
    for (std::size_t r = 0; r < g.height; ++r) {
        if (interrupted)
            throw Cancelled{};
        if (std::size(board[r]) != g.width)
            throw std::invalid_argument("ragged grid");
        for (std::size_t c = 0; c < g.width; ++c) {
            const auto v = board[r][c];
            if constexpr (std::is_integral_v<T>) {
                if (compare(value_of(v), value_of(std::numeric_limits<Bounds>::lowest())) < 0 ||
                    compare(value_of(v), value_of(std::numeric_limits<Bounds>::max())) > 0)
                    throw std::invalid_argument("grid_as: integer out of range");
            }
            data.push_back(static_cast<T>(v));
        }
    }
    g.cells = std::move(data);
    return g;
}
template <class Board> Grid copy_grid(const Board &board, const GridOptions &options, Budget &budget) {
    using T = std::remove_cvref_t<decltype(board[0][0])>;
    if constexpr (std::is_arithmetic_v<T>) {
        if (options.detail_cells.type != typeid(void))
            throw std::invalid_argument("cell formatter type does not match grid element type");
        return copy_grid<Stored<T>>(board, budget);
    } else {
        static_assert(std::is_copy_constructible_v<T> && !std::is_pointer_v<T>,
                      "composite grid elements must be copyable values, not raw pointers");
        const auto &callbacks = options.detail_cells;
        if (!callbacks.formatter)
            throw std::invalid_argument("composite grid requires set_cell_formatter<T>(...)");
        if (callbacks.type != typeid(T))
            throw std::invalid_argument("cell formatter type does not match grid element type");
        Grid g;
        g.height = std::size(board);
        if (!g.height || !(g.width = std::size(board[0])))
            throw std::invalid_argument("grid height/width is zero");
        for (std::size_t r = 0; r < g.height; ++r)
            if (std::size(board[r]) != g.width)
                throw std::invalid_argument("ragged grid");
        const auto count = product(g.height, g.width);
        budget.check(sum_bytes(sizeof(CompositeStorage<T>) + 2 * sizeof(void *), product(count, sizeof(T))));
        auto stored = std::make_shared<CompositeStorage<T>>();
        stored->values.reserve(count);
        const auto extra_bytes = [&](const T &cell) {
            return callbacks.extra_bytes ? callbacks.extra_bytes(std::addressof(cell)) : dynamic_bytes(cell);
        };
        for (std::size_t r = 0; r < g.height; ++r) {
            if (interrupted)
                throw Cancelled{};
            for (std::size_t c = 0; c < g.width; ++c) {
                const auto &cell = board[r][c];
                budget.check(sum_bytes(stored->bytes(), extra_bytes(cell)));
                stored->values.push_back(cell);
                stored->extra = sum_bytes(stored->extra, extra_bytes(stored->values.back()));
                budget.check(stored->bytes());
            }
        }
        g.composite = std::move(stored);
        return g;
    }
}
inline void prepare_summaries(Grid &grid, const GridOptions &options, Budget &budget) {
    const auto rows = product(grid.height, options.row_summaries.size());
    const auto cols = product(grid.width, options.col_summaries.size());
    budget.check(sum_bytes(grid.bytes(), product(sum_bytes(rows, cols), sizeof(SummaryValue))));
    grid.row_summaries.reserve(rows);
    grid.col_summaries.reserve(cols);
    for (bool by_row : {true, false}) {
        const auto &definitions = by_row ? options.row_summaries : options.col_summaries;
        auto &results = by_row ? grid.row_summaries : grid.col_summaries;
        const auto count = by_row ? grid.height : grid.width;
        const auto length = by_row ? grid.width : grid.height;
        for (const auto &definition : definitions) {
            if (definition.detail_extract && definition.detail_type != grid.type())
                throw std::invalid_argument(
                    "summary extractor type does not match stored grid element type: " + definition.label);
            for (std::size_t axis = 0; axis < count; ++axis) {
                if (interrupted)
                    throw Cancelled{};
                SummaryAccumulator accumulator(definition.kind);
                for (std::size_t offset = 0; offset < length; ++offset) {
                    const auto row = by_row ? axis : offset, col = by_row ? offset : axis;
                    const auto index = row * grid.width + col;
                    if (grid.composite && !grid.composite->present(index))
                        continue;
                    const auto value =
                        definition.detail_extract
                            ? definition.detail_extract(grid.cell_pointer(index), row, col)
                        : grid.composite
                            ? grid.composite->summary_value(index, definition.kind == Summary::Kind::Count)
                            : std::visit(
                                  [&](const auto &cells) {
                                      return default_summary_value(cells[index],
                                                                   definition.kind == Summary::Kind::Count);
                                  },
                                  grid.cells);
                    accumulator.add(value);
                }
                results.push_back(accumulator.result());
            }
        }
    }
    budget.check(grid.bytes());
}

struct Marker {
    GridId grid;
    std::size_t row, col;
    std::string text;
    Style style;
};
struct Frame {
    FrameInfo info;
    std::size_t source_index = 0, charged_bytes = 0;
    std::vector<Value> scalars;
    Value score;
    std::string action;
    std::vector<std::optional<Grid>> grids;
    std::vector<std::optional<WallGrid>> walls;
    std::vector<Marker> markers;
};
struct GridDef {
    std::string name;
    GridOptions options;
    std::optional<Grid> fixed;
    std::optional<WallGrid> walls;
    std::size_t height = 0, width = 0;
    std::type_index type{typeid(void)};
    double low = std::numeric_limits<double>::infinity(), high = -std::numeric_limits<double>::infinity();
    int display_width = 2;
    double recorded_low = 0, recorded_high = 0;
    int recorded_width = 2;
    bool range_saved = false;
};
inline Value cell_value(const Grid &g, const GridDef &d, std::size_t r, std::size_t c) {
    if (!g.composite)
        return g.at(r, c);
    return d.options.detail_cells.color_value
               ? d.options.detail_cells.color_value(g.composite->at(r * g.width + c))
               : Value{};
}
struct CaseData {
    std::string name;
    TimelineKind timeline = TimelineKind::Finite;
    std::vector<GridDef> grids;
    std::vector<Frame> frames;
    std::vector<Value> static_scalars;
    Evaluation evaluation;
    bool complete = false, failed = false;
    std::size_t observations = 0, memory_bytes = 0;
    std::string diagnostic;
};
inline void score_check(Value v) {
    if (v.index() == 3 && !std::isfinite(std::get<double>(v)))
        throw std::invalid_argument("score must be finite");
}
} // namespace detail

class Recorder;
class FrameBuilder {
    friend class Recorder;
    Recorder *owner_;
    detail::Frame data_;
    std::size_t charged_ = 0;
    std::size_t action_bytes_ = 0, info_bytes_ = 0;
    bool active_ = true;
    void require_open() const;
    void replace_charge(std::size_t &previous, std::size_t bytes);
    void charge(std::size_t n);
    void ensure_grid(GridId id);
    void put_grid(GridId id, detail::Grid g);

  public:
    explicit FrameBuilder(Recorder &owner);
    FrameBuilder(const FrameBuilder &) = delete;
    FrameBuilder &operator=(const FrameBuilder &) = delete;
    FrameBuilder(FrameBuilder &&b) noexcept
        : owner_(b.owner_), data_(std::move(b.data_)), charged_(b.charged_), action_bytes_(b.action_bytes_),
          info_bytes_(b.info_bytes_), active_(b.active_) {
        b.active_ = false;
    }
    FrameBuilder &operator=(FrameBuilder &&) = delete;
    ~FrameBuilder();
    template <class T> void set(MetricId id, T v) {
        require_open();
        if (id.value >= data_.scalars.size())
            throw std::invalid_argument("unknown MetricId: " + std::to_string(id.value));
        data_.scalars[id.value] = value_of(v);
    }
    template <class T> void score(T v) {
        require_open();
        const auto value = value_of(v);
        detail::score_check(value);
        data_.score = value;
    }
    void action(std::string text);
    void info(FrameInfo info);
    void marker(GridId id, CellPosition p, std::string text = "@", Style style = {}) {
        marker(id, p.row, p.col, std::move(text), style);
    }
    template <class Board> void grid(const Board &b) { grid(GridId{0}, b); }
    template <class Board> void grid(GridId id, const Board &b);
    template <std::integral T, class Board> void grid_as(const Board &b) { grid_as<T>(GridId{0}, b); }
    template <std::integral T, class Board> void grid_as(GridId id, const Board &b);
    void marker(std::size_t r, std::size_t c, std::string text = "@", Style style = {}) {
        marker(GridId{0}, r, c, std::move(text), style);
    }
    void marker(GridId id, std::size_t r, std::size_t c, std::string text = "@", Style style = {});
    template <class Path> void path(GridId id, const Path &path, std::string text = ".", Style style = {}) {
        require_open();
        for (const auto &[r, c] : path)
            marker(id, static_cast<std::size_t>(r), static_cast<std::size_t>(c), text, style);
    }
    void walls(const WallGrid &w) { walls(GridId{0}, w); }
    void walls(GridId id, const WallGrid &w);
};
class Recorder {
    friend class FrameBuilder;
    const AppConfig &config_;
    detail::CaseData &data_;
    detail::Budget &budget_;
    bool finished_ = false, pending_ = false;
    void require_open() const {
        if (finished_)
            throw std::logic_error("case already finished");
        check_cancel();
    }
    void ensure(GridId id) {
        require_open();
        if (data_.grids.empty() && id.value == 0)
            add_grid("grid", config_.grid_defaults);
        if (id.value >= data_.grids.size())
            throw std::invalid_argument("unknown GridId");
    }
    void shape(GridId id, const detail::Grid &g) {
        auto &d = data_.grids.at(id.value);
        if (d.height && (d.height != g.height || d.width != g.width || d.type != g.type()))
            throw std::invalid_argument("grid shape/type changed");
        if (d.options.detail_cells.type != typeid(void) && d.options.detail_cells.type != g.type())
            throw std::invalid_argument("cell formatter type does not match grid element type");
        d.height = g.height;
        d.width = g.width;
        d.type = g.type();
        Value low, high;
        const auto include = [&](Value v) {
            if (!std::isfinite(detail::number(v)))
                return;
            if (low.index() == 0 || detail::compare(v, low) < 0)
                low = v;
            if (high.index() == 0 || detail::compare(v, high) > 0)
                high = v;
        };
        if (g.composite) {
            if (d.options.detail_cells.color_value)
                for (std::size_t r = 0; r < g.height; ++r) {
                    check_cancel();
                    for (std::size_t c = 0; c < g.width; ++c)
                        include(detail::cell_value(g, d, r, c));
                }
        } else {
            std::visit(
                [&](const auto &values) {
                    for (const auto raw : values)
                        include(value_of(raw));
                },
                g.cells);
        }
        if (low.index() != 0) {
            d.low = std::min(d.low, detail::number(low));
            d.high = std::max(d.high, detail::number(high));
            if (!g.composite && !g.characters() && !d.options.formatter) {
                const auto length = std::max(detail::format(low, d.options.format).size(),
                                             detail::format(high, d.options.format).size());
                d.display_width =
                    std::max(d.display_width, static_cast<int>(std::min<std::size_t>(12, length)));
            }
        }
    }

    void summaries(GridId id, detail::Grid &grid) {
        auto &definition = data_.grids.at(id.value);
        detail::prepare_summaries(grid, definition.options, budget_);
        for (std::size_t metric = 0; metric < definition.options.col_summaries.size(); ++metric) {
            const auto fmt =
                definition.options.col_summaries[metric].format.value_or(definition.options.format);
            for (std::size_t col = 0; col < grid.width; ++col) {
                const auto text = detail::summary_text(grid.col_summaries.at(metric * grid.width + col), fmt);
                definition.display_width = std::max(definition.display_width,
                                                    static_cast<int>(std::min<std::size_t>(12, text.size())));
            }
        }
    }

  public:
    Recorder(const AppConfig &c, detail::CaseData &d, detail::Budget &b) : config_(c), data_(d), budget_(b) {
        budget_.add(detail::product(config_.static_metrics.size(), sizeof(Value)));
        data_.static_scalars.resize(config_.static_metrics.size());
    }
    template <class T> void set_static(StaticMetricId id, T value) {
        require_open();
        if (!data_.frames.empty())
            throw std::logic_error("static scalar after first frame");
        if (id.value >= data_.static_scalars.size())
            throw std::invalid_argument("unknown StaticMetricId: " + std::to_string(id.value));
        data_.static_scalars[id.value] = value_of(value);
    }
    void check_cancel() const {
        if (detail::interrupted)
            throw detail::Cancelled{};
    }
    void timeline(TimelineKind kind) {
        require_open();
        if (!data_.frames.empty())
            throw std::logic_error("timeline after first frame");
        data_.timeline = kind;
    }
    FrameBuilder frame() {
        require_open();
        return FrameBuilder(*this);
    }
    std::size_t frame_count() const { return data_.frames.size(); }
    std::size_t observation_count() const { return data_.observations; }
    // Lazy capture: callback executes immediately only for retained observations.
    // With sampling, the caller must mark its last observation final=true.
    template <class Capture> void record(FrameInfo info, Capture capture) {
        require_open();
        if (!config_.save_every)
            throw std::invalid_argument("save_every must be positive");
        if (data_.observations % config_.save_every && info.event.empty() && !info.final) {
            ++data_.observations;
            return;
        }
        auto f = frame();
        f.info(std::move(info));
        std::invoke(capture, f);
        push(std::move(f));
    }
    GridId add_grid(std::string name) { return add_grid(std::move(name), config_.grid_defaults); }
    GridId add_grid(std::string name, GridOptions options) {
        require_open();
        if (name.empty())
            throw std::invalid_argument("grid name must not be empty");
        if (!data_.frames.empty())
            throw std::logic_error("grid registration after first frame");
        for (const auto &d : data_.grids)
            if (d.name == name)
                throw std::invalid_argument("duplicate grid name");
        if (options.cell_width < 0 || options.cell_height < 1 || options.cell_height > 10000 ||
            options.cell_width > 10000 || options.format.digits < 0 || options.format.digits > 18)
            throw std::invalid_argument("invalid grid options");
        if (options.range && (!std::isfinite(options.range->first) || !std::isfinite(options.range->second) ||
                              options.range->first > options.range->second))
            throw std::invalid_argument("invalid heatmap range");
        if (options.detail_cells.type != typeid(void) && !options.detail_cells.formatter)
            throw std::invalid_argument("composite grid requires set_cell_formatter<T>(...)");
        if (options.row_summary_width < 1 || options.row_summary_width > 10000)
            throw std::invalid_argument("row_summary_width must be 1..10000");
        std::size_t summary_bytes = 0;
        for (const auto *definitions : {&options.row_summaries, &options.col_summaries}) {
            summary_bytes =
                detail::sum_bytes(summary_bytes, detail::product(definitions->capacity(), sizeof(Summary)));
            for (const auto &definition : *definitions) {
                if (definition.format && (definition.format->digits < 0 || definition.format->digits > 18))
                    throw std::invalid_argument("summary digits must be 0..18");
                summary_bytes = detail::sum_bytes(summary_bytes, definition.label.capacity() + 1);
            }
        }
        budget_.add(detail::sum_bytes(sizeof(detail::GridDef) + name.size(), summary_bytes));
        detail::GridDef d;
        d.name = std::move(name);
        d.options = std::move(options);
        data_.grids.push_back(std::move(d));
        return {data_.grids.size() - 1};
    }
    template <class Board> void set_static_grid(const Board &b) { set_static_grid(GridId{0}, b); }
    template <class Board> void set_static_grid(GridId id, const Board &b) {
        ensure(id);
        if (!data_.frames.empty())
            throw std::logic_error("static grid after first frame");
        auto &d = data_.grids.at(id.value);
        if (d.fixed)
            throw std::logic_error("static grid already set");
        auto g = detail::copy_grid(b, d.options, budget_);
        shape(id, g);
        summaries(id, g);
        budget_.add(g.bytes());
        d.fixed = std::move(g);
    }
    void set_static_walls(const WallGrid &w) { set_static_walls(GridId{0}, w); }
    void set_static_walls(GridId id, const WallGrid &w) {
        ensure(id);
        w.validate();
        if (!data_.frames.empty())
            throw std::logic_error("static walls after first frame");
        auto &d = data_.grids.at(id.value);
        if (d.walls)
            throw std::logic_error("static walls already set");
        budget_.add(w.down.size() + w.right.size());
        d.walls = w;
    }
    void push(FrameBuilder &&frame) {
        require_open();
        if (!frame.active_ || frame.owner_ != this)
            throw std::logic_error("invalid FrameBuilder owner/lifetime");
        auto &f = frame.data_;
        for (std::size_t i = 0; i < data_.grids.size(); ++i) {
            auto &d = data_.grids[i];
            if (!d.fixed && (i >= f.grids.size() || !f.grids[i]))
                throw std::invalid_argument("missing dynamic grid: " + d.name);
            const auto *w = i < f.walls.size() && f.walls[i] ? &*f.walls[i] : (d.walls ? &*d.walls : nullptr);
            if (w && (w->height != d.height || w->width != d.width))
                throw std::invalid_argument("wall/grid shape mismatch");
        }
        for (const auto &m : f.markers) {
            const auto &d = data_.grids.at(m.grid.value);
            if (m.row >= d.height || m.col >= d.width)
                throw std::invalid_argument("marker outside grid");
        }
        if (!config_.save_every)
            throw std::invalid_argument("save_every must be positive");
        if (pending_) {
            budget_.used -= data_.frames.back().charged_bytes;
            data_.frames.pop_back();
        }
        f.source_index = data_.observations++;
        pending_ = f.source_index % config_.save_every != 0 && f.info.event.empty() && !f.info.final;
        f.charged_bytes = frame.charged_;
        if (data_.frames.size() == data_.frames.capacity()) {
            const auto old = data_.frames.capacity();
            const auto cap = old ? detail::product(old, 2) : 8;
            budget_.add(detail::product(cap - old, sizeof(detail::Frame)));
            data_.frames.reserve(cap);
        }
        data_.frames.push_back(std::move(f));
        frame.active_ = false;
    }
    void finish(Evaluation evaluation) {
        require_open();
        detail::score_check(evaluation.score);
        if (data_.observations &&
            (data_.frames.empty() || data_.frames.back().source_index + 1 != data_.observations))
            throw std::logic_error("last observation skipped: record it with FrameInfo.final=true");
        data_.evaluation = std::move(evaluation);
        data_.complete = true;
        finished_ = true;
    }
    [[noreturn]] void reject(std::string message) {
        require_open();
        throw detail::Rejected(std::move(message));
    }
};
inline FrameBuilder::FrameBuilder(Recorder &r) : owner_(&r) {
    charge(detail::product(r.config_.metrics.size(), sizeof(Value)));
    data_.scalars.resize(r.config_.metrics.size());
}
inline FrameBuilder::~FrameBuilder() {
    if (active_)
        owner_->budget_.used -= charged_;
}
inline void FrameBuilder::require_open() const {
    if (!active_)
        throw std::logic_error("frame already pushed");
    owner_->require_open();
}
inline void FrameBuilder::charge(std::size_t n) {
    require_open();
    owner_->budget_.add(n);
    charged_ += n;
}
inline void FrameBuilder::replace_charge(std::size_t &previous, std::size_t bytes) {
    charge(bytes > previous ? bytes - previous : 0);
    if (bytes < previous) {
        owner_->budget_.used -= previous - bytes;
        charged_ -= previous - bytes;
    }
    previous = bytes;
}
inline void FrameBuilder::info(FrameInfo info) {
    const auto bytes = detail::sum_bytes(detail::sum_bytes(info.phase.capacity(), info.event.capacity()), 2);
    replace_charge(info_bytes_, bytes);
    data_.info.turn = info.turn;
    data_.info.final = info.final;
    data_.info.phase.swap(info.phase);
    data_.info.event.swap(info.event);
}
inline void FrameBuilder::action(std::string text) {
    const auto bytes = detail::sum_bytes(text.capacity(), 1);
    replace_charge(action_bytes_, bytes);
    data_.action.swap(text);
}
inline void FrameBuilder::ensure_grid(GridId id) {
    require_open();
    owner_->ensure(id);
}
inline void FrameBuilder::put_grid(GridId id, detail::Grid g) {
    auto &d = owner_->data_.grids.at(id.value);
    if (d.fixed)
        throw std::invalid_argument("cannot overwrite static grid");
    if (data_.grids.size() <= id.value) {
        charge((id.value + 1 - data_.grids.size()) * sizeof(std::optional<detail::Grid>));
        data_.grids.resize(id.value + 1);
    }
    if (data_.grids[id.value])
        throw std::logic_error("grid already set in frame");
    owner_->shape(id, g);
    owner_->summaries(id, g);
    charge(g.bytes());
    data_.grids[id.value] = std::move(g);
}
template <class Board> void FrameBuilder::grid(GridId id, const Board &b) {
    ensure_grid(id);
    put_grid(id, detail::copy_grid(b, owner_->data_.grids.at(id.value).options, owner_->budget_));
}
template <std::integral T, class Board> void FrameBuilder::grid_as(GridId id, const Board &b) {
    static_assert(std::is_integral_v<std::remove_cvref_t<decltype(b[0][0])>>,
                  "grid_as accepts integer source cells");
    ensure_grid(id);
    put_grid(id, detail::copy_grid<detail::Stored<T>, T>(b, owner_->budget_));
}
inline void FrameBuilder::marker(GridId id, std::size_t r, std::size_t c, std::string text, Style style) {
    ensure_grid(id);
    charge(detail::sum_bytes(sizeof(detail::Marker) * 2, detail::sum_bytes(text.capacity(), 1)));
    data_.markers.push_back({id, r, c, std::move(text), style});
}
inline void FrameBuilder::walls(GridId id, const WallGrid &w) {
    ensure_grid(id);
    w.validate();
    if (data_.walls.size() <= id.value) {
        charge((id.value + 1 - data_.walls.size()) * sizeof(std::optional<WallGrid>));
        data_.walls.resize(id.value + 1);
    }
    if (data_.walls[id.value])
        throw std::logic_error("walls already set in frame");
    charge(w.down.size() + w.right.size());
    data_.walls[id.value] = w;
}
} // namespace ahcvis

namespace ahcvis::detail {
enum Key { None = 0, Escape = 256, Left, Right, Up, Down, Home, End, PageUp, PageDown, Delete, Resize };
class KeyDecoder {
    std::string pending_;
    std::chrono::steady_clock::time_point escape_time_{};

  public:
    void feed(std::string_view s) {
        if (pending_.empty())
            escape_time_ = std::chrono::steady_clock::now();
        pending_ += s;
    }
    int next(bool expire = false) {
        if (pending_.empty())
            return None;
        unsigned char c = static_cast<unsigned char>(pending_[0]);
        if (c != 27) {
            pending_.erase(0, 1);
            return c == 127 ? 8 : c == '\r' ? '\n' : static_cast<int>(c);
        }
        if (pending_.size() == 1) {
            if (!expire && std::chrono::steady_clock::now() - escape_time_ < std::chrono::milliseconds(40))
                return None;
            pending_.clear();
            return Escape;
        }
        if (pending_[1] != '[' && pending_[1] != 'O') {
            pending_.erase(0, 1);
            return Escape;
        }
        std::size_t end = 2;
        while (end < pending_.size() && !(pending_[end] >= 0x40 && pending_[end] <= 0x7e))
            ++end;
        if (end == pending_.size()) {
            if (expire || std::chrono::steady_clock::now() - escape_time_ > std::chrono::milliseconds(100))
                pending_.clear();
            return None;
        }
        auto seq = pending_.substr(0, end + 1);
        pending_.erase(0, end + 1);
        switch (seq.back()) {
        case 'A':
            return Up;
        case 'B':
            return Down;
        case 'C':
            return Right;
        case 'D':
            return Left;
        case 'H':
            return Home;
        case 'F':
            return End;
        case '~':
            if (seq == "\x1b[5~")
                return PageUp;
            if (seq == "\x1b[6~")
                return PageDown;
            if (seq == "\x1b[1~" || seq == "\x1b[7~")
                return Home;
            if (seq == "\x1b[4~" || seq == "\x1b[8~")
                return End;
            if (seq == "\x1b[3~")
                return Delete;
            break;
        default:
            break;
        }
        return None;
    }
};
// Applies to interactive output and --dump (including diagnostics). Redirected bytes stay UTF-8.
class Utf8Output {
#ifdef _WIN32
    UINT previous_ = 0;
#endif
  public:
    Utf8Output() {
#ifdef _WIN32
        previous_ = GetConsoleOutputCP();
        if (previous_ && !SetConsoleOutputCP(CP_UTF8))
            throw std::runtime_error("cannot enable UTF-8 console output");
#endif
    }
    Utf8Output(const Utf8Output &) = delete;
    Utf8Output &operator=(const Utf8Output &) = delete;
    ~Utf8Output() {
#ifdef _WIN32
        if (previous_)
            SetConsoleOutputCP(previous_);
#endif
    }
};
class Terminal {
#ifdef _WIN32
    HANDLE input_ = GetStdHandle(STD_INPUT_HANDLE), output_ = GetStdHandle(STD_OUTPUT_HANDLE);
    DWORD input_mode_ = 0, output_mode_ = 0;
    bool changed_ = false;
    int repeated_ = 0, repeat_key_ = None;
    static BOOL WINAPI control(DWORD event) {
        if (event == CTRL_C_EVENT || event == CTRL_BREAK_EVENT) {
            interrupted = 1;
            return TRUE;
        }
        return FALSE;
    }
#else
    termios saved_{};
    bool changed_ = false;
    using Handler = void (*)(int);
    Handler previous_ = SIG_DFL;
    KeyDecoder decoder_;
#endif
  public:
    static bool available() {
#ifdef _WIN32
        DWORD a = 0, b = 0;
        return GetConsoleMode(GetStdHandle(STD_INPUT_HANDLE), &a) &&
               GetConsoleMode(GetStdHandle(STD_OUTPUT_HANDLE), &b);
#else
        return ::isatty(STDIN_FILENO) && ::isatty(STDOUT_FILENO);
#endif
    }
    Terminal() {
        if (!available())
            throw std::runtime_error("interactive terminal required (or use --dump)");
        interrupted = 0;
#ifdef _WIN32
        GetConsoleMode(input_, &input_mode_);
        GetConsoleMode(output_, &output_mode_);
        if (!SetConsoleMode(output_, output_mode_ | ENABLE_VIRTUAL_TERMINAL_PROCESSING))
            throw std::runtime_error("cannot enable VT output");
        const DWORD mode =
            (input_mode_ | ENABLE_WINDOW_INPUT | ENABLE_EXTENDED_FLAGS | ENABLE_PROCESSED_INPUT) &
            ~static_cast<DWORD>(ENABLE_QUICK_EDIT_MODE | ENABLE_LINE_INPUT | ENABLE_ECHO_INPUT |
                                ENABLE_VIRTUAL_TERMINAL_INPUT);
        if (!SetConsoleMode(input_, mode)) {
            SetConsoleMode(output_, output_mode_);
            throw std::runtime_error("cannot enable console input");
        }
        if (!SetConsoleCtrlHandler(control, TRUE)) {
            SetConsoleMode(input_, input_mode_);
            SetConsoleMode(output_, output_mode_);
            throw std::runtime_error("cannot install interrupt handler");
        }
        changed_ = true;
#else
        if (tcgetattr(STDIN_FILENO, &saved_) < 0)
            throw std::runtime_error("tcgetattr failed");
        auto mode = saved_;
        mode.c_lflag &= static_cast<tcflag_t>(~(ICANON | ECHO | IEXTEN));
        mode.c_iflag &= static_cast<tcflag_t>(~(IXON | ICRNL));
        mode.c_cc[VMIN] = 0;
        mode.c_cc[VTIME] = 0;
        if (tcsetattr(STDIN_FILENO, TCSANOW, &mode) < 0)
            throw std::runtime_error("tcsetattr failed");
        changed_ = true;
        previous_ = std::signal(SIGINT, signal_handler);
#endif
        std::cout << "\x1b[?1049h\x1b[?25l\x1b[0m" << std::flush;
    }
    Terminal(const Terminal &) = delete;
    Terminal &operator=(const Terminal &) = delete;
    ~Terminal() {
        if (!changed_)
            return;
        std::cout << "\x1b[0m\x1b[?25h\x1b[?1049l" << std::flush;
#ifdef _WIN32
        SetConsoleMode(input_, input_mode_);
        SetConsoleMode(output_, output_mode_);
        SetConsoleCtrlHandler(control, FALSE);
#else
        tcsetattr(STDIN_FILENO, TCSANOW, &saved_);
        std::signal(SIGINT, previous_);
#endif
    }
    std::pair<int, int> size() const {
#ifdef _WIN32
        CONSOLE_SCREEN_BUFFER_INFO info{};
        if (GetConsoleScreenBufferInfo(output_, &info))
            return {info.srWindow.Right - info.srWindow.Left + 1,
                    info.srWindow.Bottom - info.srWindow.Top + 1};
#else
        winsize size{};
        if (ioctl(STDOUT_FILENO, TIOCGWINSZ, &size) == 0 && size.ws_col && size.ws_row)
            return {size.ws_col, size.ws_row};
#endif
        return {0, 0};
    }
    int read_key(int timeout) {
#ifdef _WIN32
        if (repeated_ > 0) {
            --repeated_;
            return repeat_key_;
        }
        if (WaitForSingleObject(input_, static_cast<DWORD>(timeout)) != WAIT_OBJECT_0)
            return None;
        INPUT_RECORD record{};
        DWORD count = 0;
        if (!ReadConsoleInputW(input_, &record, 1, &count) || !count)
            return None;
        if (record.EventType == WINDOW_BUFFER_SIZE_EVENT)
            return Resize;
        if (record.EventType != KEY_EVENT || !record.Event.KeyEvent.bKeyDown)
            return None;
        const auto &key = record.Event.KeyEvent;
        int result = None;
        switch (key.wVirtualKeyCode) {
        case VK_LEFT:
            result = Left;
            break;
        case VK_RIGHT:
            result = Right;
            break;
        case VK_UP:
            result = Up;
            break;
        case VK_DOWN:
            result = Down;
            break;
        case VK_HOME:
            result = Home;
            break;
        case VK_END:
            result = End;
            break;
        case VK_PRIOR:
            result = PageUp;
            break;
        case VK_NEXT:
            result = PageDown;
            break;
        case VK_ESCAPE:
            result = Escape;
            break;
        case VK_RETURN:
            result = '\n';
            break;
        case VK_BACK:
            result = 8;
            break;
        default:
            if (key.uChar.UnicodeChar > 0 && key.uChar.UnicodeChar < 128)
                result = key.uChar.UnicodeChar;
            break;
        }
        repeat_key_ = result;
        repeated_ = std::max(0, static_cast<int>(key.wRepeatCount) - 1);
        return result;
#else
        int key = decoder_.next();
        if (key)
            return key;
        pollfd fd{STDIN_FILENO, POLLIN, 0};
        const int ready = poll(&fd, 1, timeout);
        if (ready < 0) {
            if (errno == EINTR)
                return None;
            throw std::runtime_error("poll failed");
        }
        if (ready > 0 && (fd.revents & (POLLHUP | POLLERR | POLLNVAL)))
            throw Cancelled{};
        if (ready > 0 && (fd.revents & POLLIN)) {
            char bytes[128];
            const auto n = ::read(STDIN_FILENO, bytes, sizeof(bytes));
            if (n > 0)
                decoder_.feed(std::string_view(bytes, static_cast<std::size_t>(n)));
        }
        return decoder_.next();
#endif
    }
};
struct Pixel {
    char32_t ch = U' ';
    Style style;
    unsigned char columns = 1; // 0 marks the second column of a wide glyph.
    bool operator==(const Pixel &) const = default;
};
struct Screen {
    int width, height;
    std::vector<Pixel> pixels;
    Screen(int w, int h) : width(w), height(h) {
        if (w < 1 || h < 1 || w > 10000 || h > 10000)
            throw std::invalid_argument("screen dimensions must be 1..10000");
        pixels.resize(product(static_cast<std::size_t>(w), static_cast<std::size_t>(h)));
    }
    void put(int x, int y, std::string_view text, Style style = {}) {
        if (y < 0 || y >= height)
            return;
        const auto clear = [&](int col) {
            auto &p = pixels[static_cast<std::size_t>(y * width + col)];
            if (!p.columns && col > 0) {
                auto &left = pixels[static_cast<std::size_t>(y * width + col - 1)];
                left = {U' ', left.style, 1};
            } else if (p.columns == 2 && col + 1 < width) {
                auto &right = pixels[static_cast<std::size_t>(y * width + col + 1)];
                right = {U' ', right.style, 1};
            }
            p = {U' ', p.style, 1};
        };
        const auto safe = display_text(text);
        for (std::size_t i = 0; i < safe.size();) {
            if (x >= width)
                break;
            const auto c = read_utf8(safe, i);
            const auto columns = glyph_columns(c.value);
            // A clipped wide glyph leaves spaces, never half a character.
            for (int k = 0; k < columns; ++k)
                if (x + k >= 0 && x + k < width) {
                    clear(x + k);
                    pixels[static_cast<std::size_t>(y * width + x + k)] = {U' ', style, 1};
                }
            if (x >= 0 && x + columns <= width) {
                pixels[static_cast<std::size_t>(y * width + x)] = {c.value, style,
                                                                   static_cast<unsigned char>(columns)};
                if (columns == 2)
                    pixels[static_cast<std::size_t>(y * width + x + 1)] = {0, style, 0};
            }
            x += columns;
            i += c.bytes;
        }
    }
    void blit(const Screen &source, int x0, int y0) {
        for (int y = 0; y < source.height; ++y)
            for (int x = 0; x < source.width; ++x) {
                const auto &p = source.pixels[static_cast<std::size_t>(y * source.width + x)];
                if (p.columns) {
                    std::string text;
                    append_utf8(text, p.ch);
                    put(x0 + x, y0 + y, text, p.style);
                }
            }
    }
    std::string plain() const {
        std::string out;
        for (int y = 0; y < height; ++y) {
            for (int x = 0; x < width; ++x) {
                const auto &p = pixels[static_cast<std::size_t>(y * width + x)];
                if (p.columns)
                    append_utf8(out, p.ch);
            }
            out += '\n';
        }
        return out;
    }
};
inline std::string fit(std::string s, int width, bool right = false) {
    if (width <= 0)
        return {};
    const auto w = static_cast<std::size_t>(width);
    s = display_text(s);
    auto used = text_columns(s);
    if (used > w) {
        s.resize(prefix_bytes(s, w - 1));
        s += '~';
        used = text_columns(s);
    }
    if (right)
        s.insert(0, w - used, ' ');
    else
        s.append(w - used, ' ');
    return s;
}
inline std::string style_sequence(Style s) {
    const auto code = [](int c, bool bg) {
        if (c < 0)
            return bg ? 49 : 39;
        c = std::clamp(c, 0, 15);
        return (bg ? 40 : 30) + (c % 8) + (c >= 8 ? 60 : 0);
    };
    return "\x1b[" + std::to_string(code(s.foreground, false)) + ";" +
           std::to_string(code(s.background, true)) + "m";
}
class Painter {
    std::optional<Screen> previous_;

  public:
    void draw(const Screen &screen) {
        const bool full =
            !previous_ || previous_->width != screen.width || previous_->height != screen.height;
        std::string out = full ? "\x1b[2J" : "";
        for (int y = 0; y < screen.height; ++y) {
            auto first = screen.pixels.begin() + static_cast<std::ptrdiff_t>(y * screen.width);
            if (!full &&
                std::equal(first, first + screen.width,
                           previous_->pixels.begin() + static_cast<std::ptrdiff_t>(y * screen.width)))
                continue;
            out += "\x1b[" + std::to_string(y + 1) + ";1H";
            Style style{-2, -2};
            for (int x = 0; x < screen.width; ++x) {
                const auto &pixel = screen.pixels[static_cast<std::size_t>(y * screen.width + x)];
                if (!pixel.columns)
                    continue;
                if (pixel.style != style) {
                    style = pixel.style;
                    out += style_sequence(style);
                }
                append_utf8(out, pixel.ch);
            }
        }
        if (!out.empty())
            std::cout << out << "\x1b[0m" << std::flush;
        previous_ = screen;
    }
};
struct Options {
    std::filesystem::path input, output, output_b;
    std::string only_case;
    bool dump = false, help = false;
    int cell_width = 0, cell_height = 0;
    std::optional<bool> lines;
};
inline std::size_t positive(std::string_view text) {
    std::size_t n = 0;
    auto [p, ec] = std::from_chars(text.data(), text.data() + text.size(), n);
    if (ec != std::errc{} || p != text.data() + text.size() || n == 0)
        throw std::invalid_argument("positive integer required: " + display_text(text));
    return n;
}
inline std::string path_text(const std::filesystem::path &path) {
    auto s = path.u8string();
    return std::string(s.begin(), s.end());
}
inline std::vector<std::filesystem::path> arguments(int argc, char **argv) {
    std::vector<std::filesystem::path> result;
#ifdef _WIN32
    static_cast<void>(argc);
    static_cast<void>(argv);
    int count = 0;
    auto args = CommandLineToArgvW(GetCommandLineW(), &count);
    if (!args)
        throw std::runtime_error("CommandLineToArgvW failed");
    try {
        for (int i = 1; i < count; ++i)
            result.emplace_back(args[i]);
    } catch (...) {
        LocalFree(args);
        throw;
    }
    LocalFree(args);
#else
    for (int i = 1; i < argc; ++i)
        result.emplace_back(argv[i]);
#endif
    return result;
}
inline Options parse_options(const std::vector<std::filesystem::path> &args, AppConfig &config) {
    Options o;
    std::vector<std::filesystem::path> paths;
    for (std::size_t i = 0; i < args.size(); ++i) {
        const std::string key = path_text(args[i]);
        const auto next = [&]() {
            if (++i >= args.size())
                throw std::invalid_argument("missing value for " + key);
            return path_text(args[i]);
        };
        const auto small = [&]() {
            auto n = positive(next());
            if (n > 10000)
                throw std::invalid_argument("option too large: " + key);
            return static_cast<int>(n);
        };
        if (key == "--") {
            paths.insert(paths.end(), args.begin() + static_cast<std::ptrdiff_t>(i + 1), args.end());
            break;
        } else if (key == "--help")
            o.help = true;
        else if (key == "--dump")
            o.dump = true;
        else if (key == "--case") {
            o.only_case = next();
            if (o.only_case.empty())
                throw std::invalid_argument("case name must not be empty");
        } else if (key == "--page-step")
            config.page_step = positive(next());
        else if (key == "--save-every")
            config.save_every = positive(next());
        else if (key == "--memory-mib")
            config.memory_mib = positive(next());
        else if (key == "--width")
            config.width = small();
        else if (key == "--height")
            config.height = small();
        else if (key == "--ambiguous-width")
            config.ambiguous_width = small();
        else if (key == "--fps")
            config.fps = small();
        else if (key == "--cell-width")
            o.cell_width = small();
        else if (key == "--cell-height")
            o.cell_height = small();
        else if (key == "--grid-lines")
            o.lines = true;
        else if (key == "--no-grid-lines")
            o.lines = false;
        else if (key.starts_with("--"))
            throw std::invalid_argument("unknown option: " + key);
        else
            paths.push_back(args[i]);
    }
    if (o.help)
        return o;
    if (paths.size() != 2 && paths.size() != 3)
        throw std::invalid_argument("usage: viewer IN OUT_A [OUT_B] [--help]");
    o.input = paths[0];
    o.output = paths[1];
    if (paths.size() == 3)
        o.output_b = paths[2];
    if (!config.save_every || !config.page_step || !config.memory_mib || config.fps < 1 ||
        config.fps > 1000 || config.width < 0 || config.height < 0 || config.width > 10000 ||
        config.height > 10000 || (config.ambiguous_width != 1 && config.ambiguous_width != 2))
        throw std::invalid_argument("invalid AppConfig");
    const auto valid_format = [](MetricFormat f) { return f.digits >= 0 && f.digits <= 18; };
    if (!valid_format(config.score_options.format))
        throw std::invalid_argument("score digits must be 0..18");
    for (const auto *metrics : {&config.metrics, &config.static_metrics})
        for (const auto &metric : *metrics)
            if (!valid_format(metric.format))
                throw std::invalid_argument("metric digits must be 0..18");
    return o;
}
struct CaseFiles {
    std::string name;
    std::filesystem::path input, output;
};
inline bool byte_less(const std::string &a, const std::string &b) {
    return std::lexicographical_compare(a.begin(), a.end(), b.begin(), b.end(), [](char x, char y) {
        return static_cast<unsigned char>(x) < static_cast<unsigned char>(y);
    });
}
inline std::vector<CaseFiles> candidates(const Options &o) {
    namespace fs = std::filesystem;
    std::vector<CaseFiles> cases;
    const auto regular = [](const fs::path &p) { return fs::is_regular_file(fs::symlink_status(p)); };
    if (regular(o.input) && regular(o.output))
        cases.push_back({path_text(o.input.filename()), o.input, o.output});
    else if (fs::is_directory(o.input) && fs::is_directory(o.output)) {
        std::map<std::string, fs::path> ins, outs;
        for (const auto &e : fs::directory_iterator(o.input))
            if (regular(e.path()))
                ins.emplace(path_text(e.path().filename()), e.path());
        for (const auto &e : fs::directory_iterator(o.output))
            if (regular(e.path()))
                outs.emplace(path_text(e.path().filename()), e.path());
        for (const auto &[name, path] : ins)
            if (outs.contains(name))
                cases.push_back({name, path, outs.at(name)});
        std::cerr << "matched=" << cases.size() << " input-only=" << ins.size() - cases.size()
                  << " output-only=" << outs.size() - cases.size() << '\n';
    } else
        throw std::invalid_argument("IN/OUT must both be regular files or both directories");
    if (!o.only_case.empty())
        std::erase_if(cases, [&](const auto &c) { return c.name != o.only_case; });
    if (cases.empty())
        throw std::invalid_argument("no matching cases");
    std::sort(cases.begin(), cases.end(),
              [](const auto &a, const auto &b) { return byte_less(a.name, b.name); });
    return cases;
}
inline const Grid *grid_at(const CaseData &c, const Frame &f, std::size_t id) {
    if (id >= c.grids.size())
        return nullptr;
    if (c.grids[id].fixed)
        return &*c.grids[id].fixed;
    return id < f.grids.size() && f.grids[id] ? &*f.grids[id] : nullptr;
}
inline const WallGrid *walls_at(const CaseData &c, const Frame &f, std::size_t id) {
    if (id < f.walls.size() && f.walls[id])
        return &*f.walls[id];
    return id < c.grids.size() && c.grids[id].walls ? &*c.grids[id].walls : nullptr;
}
inline std::string validity(const CaseData &c) {
    return c.evaluation.validity == Evaluation::Validity::Valid     ? "VALID"
           : c.evaluation.validity == Evaluation::Validity::Invalid ? "INVALID"
                                                                    : "UNKNOWN";
}
inline std::string extent(const CaseData &c) {
    return !c.complete ? "PARTIAL" : c.timeline == TimelineKind::Windowed ? "WINDOW END" : "FINAL";
}
inline void finalize_layout(const std::vector<CaseData *> &cases, const Options &options) {
    struct Range {
        double low = std::numeric_limits<double>::infinity(), high = -std::numeric_limits<double>::infinity();
        int width = 2;
    };
    std::map<std::string, Range> ranges;
    for (auto *c : cases)
        for (auto &d : c->grids) {
            if (!d.range_saved) {
                d.recorded_low = d.low;
                d.recorded_high = d.high;
                d.recorded_width = d.display_width;
                d.range_saved = true;
            }
            auto &r = ranges[d.name];
            r.low = std::min(r.low, d.recorded_low);
            r.high = std::max(r.high, d.recorded_high);
            r.width = std::max(r.width, d.recorded_width);
        }
    for (auto *c : cases)
        for (auto &d : c->grids) {
            const auto &r = ranges.at(d.name);
            d.low = r.low;
            d.high = r.high;
            if (d.options.zero_center) {
                d.high = std::max(std::abs(d.low), std::abs(d.high));
                d.low = -d.high;
            }
            if (d.options.range) {
                d.low = d.options.range->first;
                d.high = d.options.range->second;
            }
            d.display_width = options.cell_width     ? options.cell_width
                              : d.options.cell_width ? d.options.cell_width
                              : (d.options.formatter || d.options.detail_cells.formatter)
                                  ? std::max(10, r.width)
                                  : r.width;
            if (options.cell_height)
                d.options.cell_height = options.cell_height;
            if (options.lines)
                d.options.lines = *options.lines;
        }
}
inline void finalize_layout(std::vector<CaseData> &cases, const Options &options) {
    std::vector<CaseData *> pointers;
    for (auto &c : cases)
        pointers.push_back(&c);
    finalize_layout(pointers, options);
}
struct PaneState {
    std::size_t grid = 0, row = 0, col = 0, scalar_page = 0, static_page = 0;
    bool changed = false;
};
struct ViewState : PaneState {
    std::size_t frame = 0;
};
inline std::size_t shifted(std::size_t current, std::size_t amount, std::size_t last, bool forward) {
    current = std::min(current, last);
    return forward ? current + std::min(amount, last - current) : current - std::min(current, amount);
}
inline std::string grid_text(const Grid &g, const GridDef &d, std::size_t r, std::size_t c) {
    if (g.composite)
        return d.options.detail_cells.formatter(g.composite->at(r * g.width + c), r, c);
    Value v = g.at(r, c);
    if (d.options.formatter)
        return d.options.formatter(v, r, c);
    if (g.characters())
        return codepoint(g.character_at(r, c));
    return format(v, d.options.format, d.display_width);
}
inline Style cell_style(const Grid &g, const GridDef &d, std::size_t r, std::size_t c) {
    const auto v = cell_value(g, d, r, c);
    const double n = number(v);
    Style style;
    if (d.options.heatmap && std::isfinite(n) && std::isfinite(d.low) && std::isfinite(d.high)) {
        constexpr std::array<int, 7> colors{4, 6, 2, 10, 14, 9, 1};
        const double span = d.high - d.low;
        const double t = d.high == d.low       ? 0.5
                         : n <= d.low          ? 0.0
                         : n >= d.high         ? 1.0
                         : std::isfinite(span) ? (n - d.low) / span
                                               : (n / 2 - d.low / 2) / (d.high / 2 - d.low / 2);
        style = {15, colors[static_cast<std::size_t>(t * 6)]};
    }
    if (is_int(v) && compare(v, value_of(std::numeric_limits<std::int64_t>::min())) >= 0 &&
        compare(v, value_of(std::numeric_limits<std::int64_t>::max())) <= 0) {
        const auto key = v.index() == 1   ? std::get<std::int64_t>(v)
                         : v.index() == 4 ? static_cast<std::int64_t>(std::get<bool>(v))
                                          : static_cast<std::int64_t>(std::get<std::uint64_t>(v));
        auto it = d.options.palette.find(key);
        if (it != d.options.palette.end())
            style = it->second;
    }
    return style;
}
inline bool cell_changed(const Grid &g, const Grid &previous, const GridDef &d, std::size_t r,
                         std::size_t c) {
    if (g.composite)
        return grid_text(g, d, r, c) != grid_text(previous, d, r, c);
    return compare(g.at(r, c), previous.at(r, c)) != 0;
}
inline void draw_grid(Screen &s, int x, int y, int width, int height, const CaseData &c, const Frame &f,
                      std::size_t id, const ViewState &view, bool show_summaries = true) {
    const auto *g = grid_at(c, f, id);
    if (!g || width < 1 || height < 1)
        return;
    const auto &d = c.grids[id];
    const auto *walls = walls_at(c, f, id);
    const bool edges = d.options.lines || walls;
    const auto row_count = show_summaries ? d.options.row_summaries.size() : 0;
    const auto col_count = show_summaries ? d.options.col_summaries.size() : 0;
    const auto row_width =
        row_count
            ? sum_bytes(product(row_count, static_cast<std::size_t>(d.options.row_summary_width + 1)), 1)
            : 0;
    const auto footer_height = col_count ? sum_bytes(col_count, 1) : 0;
    const int available_width = width;
    const auto unavailable = [&] {
        s.put(x, y, clip_text("Summaries: enlarge window or z to hide", available_width), {9, -1});
    };
    if (row_width >= static_cast<std::size_t>(width) || footer_height >= static_cast<std::size_t>(height)) {
        unavailable();
        return;
    }
    width -= static_cast<int>(row_width);
    height -= static_cast<int>(footer_height);
    int left = d.options.coordinates ? static_cast<int>(std::to_string(g->height - 1).size()) + 1 : 0;
    for (std::size_t metric = 0; metric < col_count; ++metric)
        left = std::max(left, static_cast<int>(std::min<std::size_t>(
                                  10, text_columns(display_text(d.options.col_summaries[metric].label)))) +
                                  1);
    const int top = d.options.coordinates || row_count ? 1 : 0;
    if ((row_count || col_count) && (width <= left + (edges ? 2 : 0) || height <= top + (edges ? 2 : 0))) {
        unavailable();
        return;
    }
    const int cw = std::min(d.display_width, std::max(1, width - 1)),
              ch = std::min(d.options.cell_height, std::max(1, height - 1));
    const int dx = cw + (edges ? 1 : 0), dy = ch + (edges ? 1 : 0);
    const auto rows = static_cast<std::size_t>(std::max(0, (height - top - (edges ? 1 : 0) + dy - 1) / dy));
    const auto cols = static_cast<std::size_t>(std::max(0, (width - left - (edges ? 1 : 0) + dx - 1) / dx));
    const auto row0 = std::min(view.row, g->height - 1), col0 = std::min(view.col, g->width - 1);
    std::map<std::pair<std::size_t, std::size_t>, std::vector<const Marker *>> marks;
    for (const auto &m : f.markers)
        if (m.grid.value == id)
            marks[{m.row, m.col}].push_back(&m);
    const Grid *previous = nullptr;
    if (view.changed && view.frame > 0)
        previous = grid_at(c, c.frames[view.frame - 1], id);
    const auto write = [&](int px, int py, std::string text, Style style = Style{}) {
        if (px >= x + width || py >= y + height || px < x || py < y)
            return;
        s.put(px, py, clip_text(text, x + width - px), style);
    };
    if (row_count) {
        for (int line = 0; line < height; ++line)
            s.put(x + width, y + line, "|", {8, -1});
        for (std::size_t metric = 0; metric < row_count; ++metric)
            s.put(x + width + 1 + static_cast<int>(metric) * (d.options.row_summary_width + 1), y,
                  fit(d.options.row_summaries[metric].label, d.options.row_summary_width), {14, -1});
    }
    if (col_count) {
        s.put(x, y + height, std::string(static_cast<std::size_t>(width), '-'), {8, -1});
        for (std::size_t metric = 0; metric < col_count; ++metric) {
            const auto &definition = d.options.col_summaries[metric];
            const auto line = y + height + 1 + static_cast<int>(metric);
            s.put(x, line, fit(definition.label, left - 1), {14, -1});
            for (std::size_t cc = 0; cc < cols && col0 + cc < g->width; ++cc) {
                const auto col = col0 + cc;
                const int px = x + left + (edges ? 1 : 0) + static_cast<int>(cc) * dx;
                const auto text = summary_text(g->col_summaries.at(metric * g->width + col),
                                               definition.format.value_or(d.options.format), cw);
                s.put(px, line, clip_text(fit(text, cw), x + width - px), {14, -1});
            }
        }
    }
    for (std::size_t rr = 0; rr < rows && row0 + rr < g->height; ++rr) {
        const auto r = d.options.reverse_rows ? g->height - 1 - (row0 + rr) : row0 + rr;
        const int py = y + top + (edges ? 1 : 0) + static_cast<int>(rr) * dy;
        if (d.options.coordinates)
            write(x, py, fit(std::to_string(r), left - 1, true));
        if (py < y + height)
            for (std::size_t metric = 0; metric < row_count; ++metric) {
                const auto &definition = d.options.row_summaries[metric];
                const auto text =
                    summary_text(g->row_summaries.at(metric * g->height + r),
                                 definition.format.value_or(d.options.format), d.options.row_summary_width);
                s.put(x + width + 1 + static_cast<int>(metric) * (d.options.row_summary_width + 1), py,
                      fit(text, d.options.row_summary_width), {14, -1});
            }
        for (std::size_t cc = 0; cc < cols && col0 + cc < g->width; ++cc) {
            const auto col = col0 + cc;
            const int px = x + left + (edges ? 1 : 0) + static_cast<int>(cc) * dx;
            if (d.options.coordinates && rr == 0)
                write(px, y, fit(std::to_string(col), cw));
            auto style = cell_style(*g, d, r, col);
            if (previous && cell_changed(*g, *previous, d, r, col))
                style.foreground = 13;
            std::string text = grid_text(*g, d, r, col);
            const auto it = marks.find({r, col});
            if (it != marks.end()) {
                text = it->second.size() == 1 ? it->second[0]->text : "*";
                if (it->second[0]->style.foreground >= 0)
                    style.foreground = it->second[0]->style.foreground;
                if (it->second[0]->style.background >= 0)
                    style.background = it->second[0]->style.background;
            }
            std::istringstream lines(text);
            std::string line;
            for (int k = 0; k < ch; ++k) {
                if (!std::getline(lines, line))
                    line.clear();
                write(px, py + k, fit(display_text(line), cw), style);
            }
            if (edges) {
                const auto hwall = [&](std::size_t boundary) {
                    return walls && ((boundary == 0 || boundary == g->height)
                                         ? walls->outer
                                         : static_cast<bool>(walls->down[(boundary - 1) * g->width + col]));
                };
                const auto vwall = [&](std::size_t boundary) {
                    return walls &&
                           ((boundary == 0 || boundary == g->width)
                                ? walls->outer
                                : static_cast<bool>(walls->right[r * (g->width - 1) + boundary - 1]));
                };
                for (int k = 0; k < cw; ++k) {
                    write(px + k, py - 1,
                          std::string(1, hwall(d.options.reverse_rows ? r + 1 : r) ? '-'
                                         : d.options.lines                         ? '.'
                                                                                   : ' '));
                    write(px + k, py + ch,
                          std::string(1, hwall(d.options.reverse_rows ? r : r + 1) ? '-'
                                         : d.options.lines                         ? '.'
                                                                                   : ' '));
                }
                for (int k = 0; k < ch; ++k) {
                    write(px - 1, py + k, std::string(1, vwall(col) ? '|' : d.options.lines ? '.' : ' '));
                    write(px + cw, py + k,
                          std::string(1, vwall(col + 1)    ? '|'
                                         : d.options.lines ? '.'
                                                           : ' '));
                }
            }
        }
    }
}
struct MetricRef {
    bool is_static;
    std::size_t index;
};
inline const AppConfig::Metric &metric_def(const AppConfig &config, MetricRef ref) {
    return (ref.is_static ? config.static_metrics : config.metrics).at(ref.index);
}
inline Value metric_value(const CaseData &c, const Frame *frame, MetricRef ref) {
    const auto *values = ref.is_static ? &c.static_scalars : frame ? &frame->scalars : nullptr;
    return values && ref.index < values->size() ? (*values)[ref.index] : Value{};
}
inline int scalar_rows(std::size_t size, int width) {
    const auto columns = static_cast<std::size_t>(std::max(1, (width + 2) / 23));
    return static_cast<int>(std::min<std::size_t>(100000, (size + columns - 1) / columns));
}
inline std::size_t draw_scalars(Screen &s, int x, int y, int width, int height, const AppConfig &config,
                                const CaseData &c, const Frame *frame, const std::vector<MetricRef> &refs,
                                std::size_t &page) {
    const auto columns = static_cast<std::size_t>(std::max(1, (width + 2) / 23));
    const auto count = columns * static_cast<std::size_t>(std::max(0, height));
    if (!count) {
        page = 0;
        return 0;
    }
    const auto pages = (refs.size() + count - 1) / count;
    page = std::min(page, pages ? pages - 1 : 0);
    const auto first = page * count;
    for (std::size_t i = first; i < refs.size() && i < first + count; ++i) {
        const int row = static_cast<int>((i - first) / columns),
                  col = static_cast<int>((i - first) % columns);
        const auto &def = metric_def(config, refs[i]);
        s.put(x + col * 23, y + row,
              fit(display_text(def.label), 10) + " " +
                  fit(format(metric_value(c, frame, refs[i]), def.format, 10), 10, true));
    }
    return pages;
}
inline std::string page_label(std::size_t page, std::size_t pages) {
    return pages > 1 ? " " + std::to_string(std::min(page, pages - 1) + 1) + "/" + std::to_string(pages) : "";
}
inline std::vector<std::string> wrapped(const std::vector<std::string> &lines, int width) {
    std::vector<std::string> result;
    const auto columns = static_cast<std::size_t>(std::max(1, width));
    for (const auto &raw : lines) {
        const auto line = display_text(raw);
        if (line.empty())
            result.emplace_back();
        for (std::size_t i = 0; i < line.size();) {
            auto count = prefix_bytes(std::string_view(line).substr(i), columns);
            if (!count) {
                result.push_back("~"); // Width 1 cannot contain a wide glyph.
                count = read_utf8(line, i).bytes;
            } else
                result.push_back(line.substr(i, count));
            i += count;
        }
    }
    return result;
}
inline std::size_t draw_document(Screen &s, const std::vector<std::string> &lines, std::size_t &offset) {
    const auto rows = wrapped(lines, s.width);
    const auto visible = static_cast<std::size_t>(std::max(1, s.height - 5));
    const auto last = rows.size() > visible ? rows.size() - visible : 0;
    offset = std::min(offset, last);
    for (std::size_t i = offset; i < rows.size() && i - offset < visible; ++i)
        s.put(0, 3 + static_cast<int>(i - offset), rows[i]);
    if (last)
        s.put(0, s.height - 2,
              "Lines " + std::to_string(offset + 1) + "-" +
                  std::to_string(std::min(rows.size(), offset + visible)) + "/" +
                  std::to_string(rows.size()));
    return last;
}
inline void clamp_pan(PaneState &view, const GridDef &grid) {
    view.row = std::min(view.row, grid.height ? grid.height - 1 : 0);
    view.col = std::min(view.col, grid.width ? grid.width - 1 : 0);
}
inline void move_pan(PaneState &view, int key, std::size_t height, std::size_t width) {
    if (key == 'w' || key == 's')
        view.row = shifted(view.row, 1, height ? height - 1 : 0, key == 's');
    if (key == 'a' || key == 'd')
        view.col = shifted(view.col, 1, width ? width - 1 : 0, key == 'd');
}
// One cursor and playback clock shared by all panes. Each pane clamps only its displayed frame.
class Playback {
    struct Cursor {
        std::size_t frame = 0, count = 0;
        bool windowed = false;
    };
    std::vector<Cursor> cursors_;
    std::chrono::steady_clock::time_point last_tick_ = std::chrono::steady_clock::now();

  public:
    struct SavedCursor {
        std::size_t frame;
        bool at_end;
    };
    using Saved = std::map<std::string, SavedCursor>;
    bool playing = false;
    int fps;
    explicit Playback(int speed, const std::vector<CaseData> &a, const std::vector<CaseData> &b = {})
        : fps(speed) {
        reset(a, b);
    }
    void reset(const std::vector<CaseData> &a, const std::vector<CaseData> &b, const Saved &saved = {}) {
        if (!b.empty() && a.size() != b.size())
            throw std::logic_error("A/B case count mismatch");
        cursors_.clear();
        cursors_.reserve(a.size());
        playing = false;
        for (std::size_t i = 0; i < a.size(); ++i) {
            if (!b.empty() && a[i].name != b[i].name)
                throw std::logic_error("A/B case name mismatch");
            Cursor cursor;
            cursor.count = std::max(a[i].frames.size(), b.empty() ? 0 : b[i].frames.size());
            cursor.windowed = a[i].timeline == TimelineKind::Windowed ||
                              (!b.empty() && b[i].timeline == TimelineKind::Windowed);
            const auto last = cursor.count ? cursor.count - 1 : 0;
            cursor.frame = cursor.windowed ? 0 : last;
            if (const auto it = saved.find(a[i].name); it != saved.end())
                cursor.frame =
                    it->second.at_end && !cursor.windowed ? last : std::min(it->second.frame, last);
            cursors_.push_back(cursor);
        }
    }
    std::size_t position(std::size_t i) const { return cursors_[i].frame; }
    std::size_t last(std::size_t i) const { return cursors_[i].count ? cursors_[i].count - 1 : 0; }
    std::size_t displayed(std::size_t i, std::size_t count) const {
        return count ? std::min(position(i), count - 1) : 0;
    }
    void seek(std::size_t i, std::size_t frame) { cursors_[i].frame = std::min(frame, last(i)); }
    void move(std::size_t i, std::size_t amount, bool forward) {
        seek(i, shifted(position(i), amount, last(i), forward));
    }
    void toggle(std::size_t i, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now()) {
        if (playing) {
            playing = false;
            return;
        }
        if (position(i) == last(i))
            seek(i, 0);
        playing = last(i) != 0;
        last_tick_ = now;
    }
    void tick(std::size_t i, std::chrono::steady_clock::time_point now = std::chrono::steady_clock::now()) {
        if (!playing) {
            last_tick_ = now;
            return;
        }
        const auto remaining = last(i) - position(i);
        const double elapsed = std::chrono::duration<double>(now - last_tick_).count() * fps;
        if (elapsed < 1)
            return;
        // Clamp before converting the elapsed time to an integer.
        if (elapsed >= static_cast<double>(remaining)) {
            seek(i, last(i));
            playing = false;
            return;
        }
        const auto steps = static_cast<std::size_t>(elapsed);
        move(i, steps, true);
        last_tick_ += std::chrono::duration_cast<std::chrono::steady_clock::duration>(
            std::chrono::duration<double>(static_cast<double>(steps) / fps));
    }
    Saved save(const std::vector<CaseData> &cases) const {
        Saved out;
        for (std::size_t i = 0; i < cases.size(); ++i)
            out.emplace(cases[i].name,
                        SavedCursor{position(i), !cursors_[i].windowed && position(i) == last(i)});
        return out;
    }
};
inline void scroll_document(int key, int height, std::size_t &offset, std::size_t last) {
    const auto step =
        key == PageDown || key == PageUp ? static_cast<std::size_t>(std::max(1, height - 5)) : 1;
    if (key == Down || key == 'j' || key == PageDown)
        offset = shifted(offset, step, last, true);
    else if (key == Up || key == 'k' || key == PageUp)
        offset = shifted(offset, step, last, false);
    else if (key == Home)
        offset = 0;
    else if (key == End)
        offset = last;
}
inline std::string frame_caption(const CaseData &c, std::size_t index) {
    const auto &f = c.frames[index];
    std::string out = "Frame " + std::to_string(index) + "/" + std::to_string(c.frames.size() - 1);
    if (c.observations != c.frames.size() || f.info.turn || !f.info.phase.empty() || !f.info.event.empty())
        out += "  Raw " + std::to_string(f.source_index) + "/" +
               std::to_string(c.observations ? c.observations - 1 : 0);
    if (f.info.turn)
        out += "  Turn " + std::to_string(*f.info.turn);
    if (!f.info.phase.empty())
        out += "  " + display_text(f.info.phase);
    return out;
}
class Application {
    const AppConfig &config_;
    std::vector<CaseData> &cases_;
    std::vector<PaneState> views_;
    std::shared_ptr<Playback> playback_;
    bool show_summaries_ = true;
    std::vector<std::size_t> order_;
    std::vector<MetricRef> static_refs_, frame_refs_, list_refs_;
    std::size_t selected_ = 0, list_pos_ = 0, columns_page_ = 0, extra_page_ = 0;
    enum Mode {
        Detail,
        List,
        Cards,
        Help,
        Metrics,
        Cell,
        History,
        Events
    } mode_ = Detail,
      return_mode_ = Detail;
    Mode help_return_mode_ = Detail;
    std::size_t help_return_offset_ = 0, extra_last_ = 0;
    struct HistoryColumn {
        enum class Kind { Score, Metric, Turn, Info } kind;
        std::string label;
        MetricFormat format;
        std::optional<MetricRef> metric;
        struct Range {
            Value low, high;
            void add(const Value &value) {
                if (missing(value))
                    return;
                if (missing(low) || compare(value, low) < 0)
                    low = value;
                if (missing(high) || compare(value, high) > 0)
                    high = value;
            }
            Style highlight(const Value &value, Style base) const {
                if (missing(value) || missing(low) || compare(low, high) == 0)
                    return base;
                if (compare(value, low) == 0)
                    return {0, 12};
                if (compare(value, high) == 0)
                    return {0, 11};
                return base;
            }
        };
        std::array<Range, 2> ranges{};
        bool numeric_extrema() const {
            return kind == Kind::Score || (kind == Kind::Metric && !metric->is_static);
        }
        Value value(const CaseData &c, const Frame &f) const {
            if (kind == Kind::Turn)
                return f.info.turn ? value_of(*f.info.turn) : Value{};
            return metric ? metric_value(c, &f, *metric) : f.score;
        }
    };
    // One row selection and one column anchor for the entire table, including both OUTs.
    struct History {
        std::vector<HistoryColumn> columns;
        std::vector<std::size_t> events;
        std::size_t count = 0, pos = 0, column = 0;
        std::size_t frame() const { return events.empty() ? pos : events[pos]; }
    } history_;
    const std::vector<CaseData> *history_peer_ = nullptr;
    std::size_t history_side_ = 0;
    bool paired_history() const { return history_peer_ != nullptr; }
    const CaseData &history_case(std::size_t side) const {
        return (side == history_side_ ? cases_ : *history_peer_)[selected_];
    }
    std::size_t common_frames() const {
        return std::min(history_case(0).frames.size(), history_case(1).frames.size());
    }
    static std::string history_info(const Frame &f) {
        std::string text;
        for (const auto *part : {&f.info.phase, &f.info.event, &f.action})
            if (!part->empty()) {
                if (!text.empty())
                    text += " / ";
                text += display_text(*part);
            }
        return text.empty() ? "-" : text;
    }
    void open_history(bool events) {
        pause();
        mode_ = events ? Events : History;
        history_ = {};
        auto &h = history_;
        if (events) {
            const auto &frames = cases_[selected_].frames;
            for (std::size_t i = 0; i < frames.size(); ++i)
                if (!frames[i].info.event.empty())
                    h.events.push_back(i);
            h.count = h.events.size();
            const auto it = std::lower_bound(h.events.begin(), h.events.end(), frame_index());
            if (h.count)
                h.pos = std::min(static_cast<std::size_t>(it - h.events.begin()), h.count - 1);
            return;
        }
        const std::size_t sides = paired_history() ? 2 : 1;
        bool any_turn = false, identical = paired_history(), any_info = false;
        for (std::size_t side = 0; side < sides; ++side) {
            const auto &frames = history_case(side).frames;
            h.count = std::max(h.count, frames.size());
            if (frames.empty())
                identical = false;
            for (std::size_t i = 0; i < frames.size(); ++i) {
                const auto &f = frames[i];
                if (interrupted)
                    throw Cancelled{};
                any_turn |= f.info.turn.has_value();
                if (!f.info.turn || !std::cmp_equal(*f.info.turn, i))
                    identical = false;
                any_info |= !f.info.phase.empty() || !f.info.event.empty() || !f.action.empty();
            }
        }
        h.pos = h.count ? std::min(playback_->position(selected_), h.count - 1) : 0;
        using Kind = HistoryColumn::Kind;
        if (any_turn && !identical)
            h.columns.push_back({Kind::Turn, "Turn", {}, {}});
        if (any_info)
            h.columns.push_back({Kind::Info, "Info", {}, {}});
        h.columns.push_back({Kind::Score, "score", config_.score_options.format, {}});
        for (bool fixed : {false, true})
            for (auto ref : fixed ? static_refs_ : frame_refs_) {
                const auto &def = metric_def(config_, ref);
                h.columns.push_back({Kind::Metric,
                                     (fixed ? "p" : "") + std::to_string(ref.index + 1) + ":" + def.label,
                                     def.format, ref});
            }
        for (std::size_t side = 0; side < sides; ++side) {
            const auto &c = history_case(side);
            for (const auto &f : c.frames) {
                if (interrupted)
                    throw Cancelled{};
                for (auto &column : h.columns)
                    if (column.numeric_extrema())
                        column.ranges[side].add(column.value(c, f));
            }
        }
    }
    struct HistoryLayout {
        int frame_width, pane_width;
        std::size_t per, page, pages;
    };
    HistoryLayout history_layout(int width) const {
        const auto n = history_.columns.size();
        const int frame_width = std::max(8, 2 + static_cast<int>(std::to_string(history_.count).size()));
        const int pane = std::max(1, paired_history() ? (width - frame_width - 1) / 2 : width - frame_width);
        const auto per = static_cast<std::size_t>(std::max(1, pane / (paired_history() ? 12 : 22)));
        return {frame_width, pane, per, history_.column / per, (n + per - 1) / per};
    }
    std::size_t visible_rows(int height) const {
        return static_cast<std::size_t>(std::max(1, height - (mode_ == History && paired_history() ? 5 : 6)));
    }
    void draw_history(Screen &s) const {
        const auto &h = history_;
        const bool paired = paired_history();
        const auto layout = history_layout(s.width);
        const auto visible = visible_rows(s.height);
        const auto start = paired ? std::min(shifted(h.pos, visible / 2, h.count, false),
                                             h.count - std::min(h.count, visible))
                                  : h.pos / visible * visible;
        const int header = paired ? 2 : 3, bottom = s.height - 2;
        const auto title = "History: all scalars  columns " + std::to_string(layout.page + 1) + "/" +
                           std::to_string(layout.pages);
        if (paired) {
            auto heading = "A/B " + title;
            if (s.width >= 50)
                heading += "  " + display_text(cases_[selected_].name);
            s.put(0, 0, fit(heading, s.width), {0, 14});
            const int divider = layout.frame_width + layout.pane_width;
            for (int y = 1; y < bottom; ++y)
                s.put(divider, y, "|", {8, -1});
        } else
            s.put(0, 2, title);
        s.put(0, header, "Frame");
        s.put(0, bottom, " min ", {0, 12});
        s.put(5, bottom, " max ", {0, 11});
        if (!h.count)
            s.put(0, header + 1, "No frames recorded");
        const auto first = layout.page * layout.per;
        const auto last = std::min(h.columns.size(), first + layout.per);
        for (auto i = start; i < h.count && i - start < visible; ++i) {
            const int y = header + 1 + static_cast<int>(i - start);
            const Style base = i == h.pos ? Style{0, 14} : Style{};
            s.put(0, y, fit((i == h.pos ? ">" : " ") + std::to_string(i), layout.frame_width), base);
        }
        for (std::size_t side = 0; side < (paired ? 2U : 1U); ++side) {
            const auto &c = history_case(side);
            const int x = layout.frame_width + static_cast<int>(side) * (layout.pane_width + 1);
            if (paired) {
                const bool focus = side == history_side_;
                std::string label =
                    std::string(focus ? "[" : " ") + (side ? "B" : "A") + (focus ? "] " : "  ");
                if (c.frames.empty())
                    label += layout.pane_width >= 22 ? "No frames recorded" : "No frames";
                else
                    label += "0.." + std::to_string(c.frames.size() - 1);
                const auto append = [&](const std::string &text) {
                    if (label.size() + 2 + text.size() <= static_cast<std::size_t>(layout.pane_width))
                        label += "  " + text;
                };
                append(validity(c));
                append("Final " + format(c.evaluation.score, config_.score_options.format));
                s.put(x, 1, fit(label, layout.pane_width), focus ? Style{0, 14} : Style{14, -1});
            }
            const int fields = static_cast<int>(last - first);
            const int stride = paired ? std::min(22, layout.pane_width / fields) : 22;
            int extra = layout.pane_width - fields * stride;
            int next_x = x;
            for (auto j = first; j < last; ++j) {
                const auto &column = h.columns[j];
                const int cx = next_x;
                int width = stride - 1;
                if (paired && extra > 0 &&
                    text_columns(display_text(column.label)) > static_cast<std::size_t>(width)) {
                    ++width;
                    --extra;
                }
                next_x += width + 1;
                s.put(cx, header, fit(column.label, width), {14, -1});
                for (auto i = start; i < h.count && i - start < visible; ++i) {
                    const int y = header + 1 + static_cast<int>(i - start);
                    Style style = i == h.pos ? Style{0, 14} : Style{};
                    std::string text = "-";
                    if (i < c.frames.size()) {
                        const auto &f = c.frames[i];
                        if (column.kind == HistoryColumn::Kind::Info)
                            text = history_info(f);
                        else {
                            const auto value = column.value(c, f);
                            if (column.numeric_extrema())
                                style = column.ranges[side].highlight(value, style);
                            text = format(value, column.format, width);
                        }
                    }
                    s.put(cx, y, fit(text, width) + " ", style);
                }
            }
        }
        if (paired) {
            std::string legend = history_side_ ? "  focus=B/right" : "  focus=A/left";
            if (s.width >= 50)
                legend += "  b OUT  m details";
            if (s.width >= 70 && common_frames())
                legend += "  = last common";
            if (s.width >= 86)
                legend += "  - no value or frame";
            s.put(10, bottom, legend);
            s.put(0, s.height - 1,
                  s.width >= 66 ? "Left/Right columns  j/k rows  m details  Enter jump  Esc close"
                                : "<> cols  b A/B  m row  Enter go  Esc");
        }
    }
    std::string search_, status_, prompt_, entry_, comparison_grid_;
    char prompt_action_ = 0;
    enum class Sort { Name, Score, Metric } sort_ = Sort::Name;
    MetricRef sort_metric_{false, 0};
    int filter_ = 0;
    bool descending_ = false;
    std::size_t cell_row_ = 0, cell_col_ = 0;
    const Frame *current() const {
        const auto &c = cases_[selected_];
        return c.frames.empty() ? nullptr : &c.frames[frame_index()];
    }
    const GridDef *selected_grid() const {
        const auto &grids = cases_[selected_].grids;
        return grids.empty() ? nullptr : &grids[views_[selected_].grid];
    }
    bool has_annotation() const {
        const auto *f = current();
        return f && (!f->info.event.empty() || !f->action.empty());
    }
    int grid_reserve() const {
        const auto *grid = selected_grid();
        if (!grid || !current())
            return 0;
        const auto &options = grid->options;
        const auto summaries = show_summaries_ ? options.col_summaries.size() : 0;
        return options.cell_height + 3 +
               (summaries ? static_cast<int>(std::min<std::size_t>(10000, summaries)) + 1 : 0);
    }
    std::optional<std::size_t> comparison_grid(const CaseData &c) const {
        for (std::size_t i = 0; i < c.grids.size(); ++i)
            if (comparison_grid_.empty() || c.grids[i].name == comparison_grid_)
                return i;
        return {};
    }
    int card_scalar_rows(int width, int height) const {
        return std::min(scalar_rows(list_refs_.size(), width), std::max(1, (height - 5) / 3));
    }
    int card_height(int width, int height) const {
        const int limit = std::max(2, height - 5);
        const int scalars = card_scalar_rows(width, height);
        int result = std::max(2, 1 + scalars);
        for (auto id : order_) {
            const auto &c = cases_[id];
            std::size_t body = c.grids.empty() && !c.frames.empty() ? 0 : 1;
            if (!c.frames.empty()) {
                if (const auto grid = comparison_grid(c)) {
                    const auto &d = c.grids[*grid];
                    const bool edges = d.options.lines || walls_at(c, c.frames.back(), *grid);
                    body = std::min<std::size_t>(d.height, static_cast<std::size_t>(limit)) *
                               static_cast<std::size_t>(d.options.cell_height + (edges ? 1 : 0)) +
                           (d.options.coordinates || (show_summaries_ && d.options.summaries_in_cards &&
                                                      !d.options.row_summaries.empty())
                                ? 1U
                                : 0U) +
                           (edges ? 1U : 0U);
                    if (show_summaries_ && d.options.summaries_in_cards && !d.options.col_summaries.empty())
                        body = sum_bytes(body, sum_bytes(d.options.col_summaries.size(), 1));
                }
            }
            result = std::max(
                result, static_cast<int>(std::min<std::size_t>(body + 1 + static_cast<std::size_t>(scalars),
                                                               static_cast<std::size_t>(limit))));
        }
        return result;
    }
    void rebuild_order() {
        order_.clear();
        for (std::size_t i = 0; i < cases_.size(); ++i) {
            const auto &c = cases_[i];
            if (display_text(c.name).find(search_) == std::string::npos &&
                ascii(c.name).find(search_) == std::string::npos)
                continue;
            if (filter_ == 1 && c.evaluation.validity != Evaluation::Validity::Valid)
                continue;
            if (filter_ == 2 && c.evaluation.validity != Evaluation::Validity::Invalid)
                continue;
            if (filter_ == 3 && !c.failed)
                continue;
            order_.push_back(i);
        }
        std::stable_sort(order_.begin(), order_.end(), [&](std::size_t a, std::size_t b) {
            if (sort_ == Sort::Name)
                return descending_ ? byte_less(cases_[b].name, cases_[a].name)
                                   : byte_less(cases_[a].name, cases_[b].name);
            const auto value = [&](std::size_t i) -> Value {
                const auto &c = cases_[i];
                return sort_ == Sort::Score
                           ? c.evaluation.score
                           : metric_value(c, c.frames.empty() ? nullptr : &c.frames.back(), sort_metric_);
            };
            auto x = value(a), y = value(b);
            if (missing(x) != missing(y))
                return !missing(x);
            const int cmp = compare(x, y);
            return cmp == 0 ? byte_less(cases_[a].name, cases_[b].name) : descending_ ? cmp > 0 : cmp < 0;
        });
        auto it = std::find(order_.begin(), order_.end(), selected_);
        list_pos_ = it == order_.end() ? 0 : static_cast<std::size_t>(it - order_.begin());
        if (!order_.empty())
            selected_ = order_[list_pos_];
    }
    void begin_prompt(char action, std::string text) {
        pause();
        prompt_action_ = action;
        prompt_ = std::move(text);
        entry_.clear();
    }
    void submit_prompt() {
        try {
            if (prompt_action_ == '/')
                search_ = entry_, rebuild_order();
            else if (prompt_action_ == 'g') {
                std::size_t n = 0;
                auto [p, ec] = std::from_chars(entry_.data(), entry_.data() + entry_.size(), n);
                if (ec != std::errc{} || p != entry_.data() + entry_.size())
                    throw std::invalid_argument("invalid frame number");
                playback_->seek(selected_, n);
            } else if (prompt_action_ == 'T') {
                std::int64_t turn = 0;
                const auto [end, error] = std::from_chars(entry_.data(), entry_.data() + entry_.size(), turn);
                if (error != std::errc{} || end != entry_.data() + entry_.size())
                    throw std::invalid_argument("invalid turn");
                const auto &frames = cases_[selected_].frames;
                auto it = std::find_if(frames.begin(), frames.end(),
                                       [&](const auto &f) { return f.info.turn == turn; });
                if (it == frames.end())
                    throw std::invalid_argument("turn not saved (or no turn metadata)");
                playback_->seek(selected_, static_cast<std::size_t>(it - frames.begin()));
            } else if (prompt_action_ == 'i') {
                std::istringstream in(entry_);
                std::string extra;
                if (!(in >> cell_row_ >> cell_col_) || (in >> extra))
                    throw std::invalid_argument("enter row col");
                const auto *f = current();
                const auto *g = f ? grid_at(cases_[selected_], *f, views_[selected_].grid) : nullptr;
                if (!g || cell_row_ >= g->height || cell_col_ >= g->width)
                    throw std::invalid_argument("cell outside grid");
                return_mode_ = mode_;
                mode_ = Cell;
                extra_page_ = 0;
            } else if (prompt_action_ == 's') {
                std::istringstream in(entry_);
                std::string key, direction, extra;
                in >> key >> direction;
                if (in >> extra)
                    throw std::invalid_argument("sort: name/score/number/pN [asc/desc]");
                if (direction != "" && direction != "asc" && direction != "desc")
                    throw std::invalid_argument("use asc or desc");
                auto next_sort = Sort::Name;
                auto next_metric = sort_metric_;
                bool next_descending = direction == "desc";
                if (key == "name")
                    next_sort = Sort::Name;
                else if (key == "score") {
                    next_sort = Sort::Score;
                    if (direction.empty())
                        next_descending = config_.score_options.larger_is_better;
                } else {
                    const bool fixed = key.starts_with('p');
                    const auto n = positive(fixed ? key.substr(1) : key);
                    if (n > (fixed ? config_.static_metrics : config_.metrics).size())
                        throw std::invalid_argument("unknown metric number");
                    next_metric = {fixed, n - 1};
                    next_sort = Sort::Metric;
                }
                sort_ = next_sort;
                sort_metric_ = next_metric;
                descending_ = next_descending;
                rebuild_order();
            }
            status_.clear();
        } catch (const std::exception &e) {
            status_ = e.what();
        }
        prompt_action_ = 0;
        prompt_.clear();
        entry_.clear();
    }
    void move_list(std::size_t amount, bool forward) {
        if (order_.empty())
            return;
        list_pos_ = shifted(list_pos_, amount, order_.size() - 1, forward);
        selected_ = order_[list_pos_];
    }
    void cycle_case(bool forward) { move_list(1, forward); }

  public:
    Application(const AppConfig &config, std::vector<CaseData> &cases,
                std::shared_ptr<Playback> playback = {})
        : config_(config), cases_(cases), views_(cases.size()),
          playback_(playback ? std::move(playback) : std::make_shared<Playback>(config.fps, cases)) {
        if (cases.empty())
            throw std::invalid_argument("no cases to display");
        for (bool fixed : {true, false}) {
            const auto &defs = fixed ? config.static_metrics : config.metrics;
            for (std::size_t i = 0; i < defs.size(); ++i) {
                const MetricRef ref{fixed, i};
                (fixed ? static_refs_ : frame_refs_).push_back(ref);
                if (defs[i].show_in_list)
                    list_refs_.push_back(ref);
            }
        }
        rebuild_order();
    }
    bool detail_mode() const { return mode_ == Detail && !prompt_action_; }
    void set_history_peer(const std::vector<CaseData> &other, std::size_t side) {
        history_peer_ = &other;
        history_side_ = side;
    }
    bool history_focus() const { return mode_ == History || (mode_ == Metrics && return_mode_ == History); }
    bool history_help() const {
        return mode_ == Help &&
               (help_return_mode_ == History || (help_return_mode_ == Metrics && return_mode_ == History));
    }
    bool full_history_screen() const { return paired_history() && (history_focus() || history_help()); }
    void transfer_history(Application &target) {
        target.history_ = std::move(history_);
        target.mode_ = mode_;
        target.return_mode_ = return_mode_;
        target.extra_page_ = target.extra_last_ = 0;
        mode_ = Detail;
    }
    bool summary_mode() const { return !prompt_action_ && (mode_ == Detail || mode_ == Cards); }
    bool summaries_visible() const { return show_summaries_; }
    void show_summaries(bool visible) {
        show_summaries_ = visible;
        pause();
    }
    bool can_reload() const {
        return !prompt_action_ && (mode_ == Detail || mode_ == List || mode_ == Cards);
    }
    void pause() { playback_->playing = false; }
    void refresh(std::vector<PaneState> views, std::size_t selected) {
        if (views.size() != cases_.size() || selected >= cases_.size())
            throw std::logic_error("reload view mismatch");
        views_ = std::move(views);
        for (std::size_t i = 0; i < views_.size(); ++i) {
            selected_ = i;
            set_view(views_[i]);
        }
        selected_ = selected;
        pause();
        status_.clear();
        rebuild_order();
    }
    void select(std::size_t index) {
        if (index >= cases_.size())
            throw std::out_of_range("case index");
        selected_ = index;
        const auto position = std::find(order_.begin(), order_.end(), selected_);
        list_pos_ = position == order_.end() ? 0 : static_cast<std::size_t>(position - order_.begin());
        pause();
    }
    void set_view(PaneState v) {
        const auto &c = cases_[selected_];
        v.grid = c.grids.empty() ? 0 : std::min(v.grid, c.grids.size() - 1);
        if (!c.grids.empty())
            clamp_pan(v, c.grids[v.grid]);
        views_[selected_] = v;
    }
    const std::vector<PaneState> &saved_views() const { return views_; }
    std::size_t selected() const { return selected_; }
    std::size_t frame_index() const {
        return playback_->displayed(selected_, cases_[selected_].frames.size());
    }
    ViewState view() const { return {views_[selected_], frame_index()}; }
    bool playing() const { return playback_->playing; }
    void tick() { playback_->tick(selected_); }
    void sync_pan(Application &other, int key = 0) {
        auto &a = views_[selected_];
        auto &b = other.views_[other.selected_];
        const auto &left = *selected_grid();
        const auto &right = *other.selected_grid();
        // At an edge only the smaller grid is clamped. Recover the shared cursor before moving.
        a.row = std::max(a.row, b.row);
        a.col = std::max(a.col, b.col);
        move_pan(a, key, std::max(left.height, right.height), std::max(left.width, right.width));
        b.row = a.row;
        b.col = a.col;
        clamp_pan(a, left);
        clamp_pan(b, right);
    }
    void sync_controls_from(const Application &source) {
        const auto &other = source.views_[source.selected_];
        auto &v = views_[selected_];
        v.scalar_page = other.scalar_page;
        v.static_page = other.static_page;
        v.changed = other.changed;
    }
    bool key(int key, int height = 30, int width = 100, Application *linked = nullptr) {
        if (!key || key == Resize)
            return true;
        status_.clear();
        if (prompt_action_) {
            if (key == Escape)
                prompt_action_ = 0;
            else if (key == '\n')
                submit_prompt();
            else if (key == 8) {
                if (!entry_.empty())
                    entry_.pop_back();
            } else if (key >= 32 && key < 127 && entry_.size() < 1000)
                entry_ += static_cast<char>(key);
            return true;
        }
        if (key == 'q' || key == 3)
            return false;
        if (key == 'z' && summary_mode()) {
            show_summaries(!show_summaries_);
            return true;
        }
        if (key == '?') {
            pause();
            if (mode_ == Help) {
                mode_ = help_return_mode_;
                extra_page_ = help_return_offset_;
            } else {
                help_return_mode_ = mode_;
                help_return_offset_ = extra_page_;
                mode_ = Help;
                extra_page_ = 0;
            }
            return true;
        }
        if (mode_ == History || mode_ == Events) {
            auto &h = history_;
            if (key == Escape || key == '\t')
                mode_ = Detail;
            else if (key == '\n') {
                if (h.count)
                    playback_->seek(selected_, h.frame());
                mode_ = Detail;
            } else if (key == 'm' && h.count) {
                return_mode_ = mode_;
                mode_ = Metrics;
                extra_page_ = 0;
            } else if (mode_ == History && paired_history() && key == '=') {
                const auto n = common_frames();
                if (n)
                    h.pos = n - 1;
            } else if (mode_ == History && (key == Right || key == Left || key == 'o' || key == 'u')) {
                const auto layout = history_layout(width);
                const auto page = shifted(layout.page, 1, layout.pages - 1, key == Right || key == 'o');
                if (page != layout.page)
                    h.column = page * layout.per;
            } else if (h.count) {
                if (key == Home)
                    h.pos = 0;
                else if (key == End)
                    h.pos = h.count - 1;
                else if (key == Down || key == 'j' || key == PageDown)
                    h.pos = shifted(h.pos, key == PageDown ? visible_rows(height) : 1, h.count - 1, true);
                else if (key == Up || key == 'k' || key == PageUp)
                    h.pos = shifted(h.pos, key == PageUp ? visible_rows(height) : 1, h.count - 1, false);
            }
            return true;
        }
        if (mode_ == Help || mode_ == Metrics || mode_ == Cell) {
            if (key == Escape || key == '\t' || key == '\n' || key == 'm') {
                if (mode_ == Help) {
                    mode_ = help_return_mode_;
                    extra_page_ = help_return_offset_;
                } else
                    mode_ = return_mode_;
            } else
                scroll_document(key, height, extra_page_, extra_last_);
            return true;
        }
        if (key == 'm') {
            pause();
            return_mode_ = mode_;
            mode_ = Metrics;
            extra_page_ = 0;
            return true;
        }
        auto &v = views_[selected_];
        const auto &c = cases_[selected_];
        if (mode_ == List || mode_ == Cards) {
            const auto page = static_cast<std::size_t>(
                std::max(1, mode_ == Cards ? (height - 5) / card_height(width, height) : height - 6));
            if (key == Down || key == 'j')
                move_list(1, true);
            else if (key == Up || key == 'k')
                move_list(1, false);
            else if (key == PageDown)
                move_list(page, true);
            else if (key == PageUp)
                move_list(page, false);
            else if (key == Home)
                move_list(order_.size(), false);
            else if (key == End)
                move_list(order_.size(), true);
            else if (key == '\n' && !order_.empty()) {
                playback_->seek(selected_, playback_->last(selected_));
                mode_ = Detail;
            } else if (key == Escape || key == '\t')
                mode_ = Detail;
            else if (key == 'v')
                mode_ = mode_ == List ? Cards : List;
            else if (key == '/')
                begin_prompt('/', "case name contains:");
            else if (key == 's')
                begin_prompt('s', "sort name/score/number/pN [asc/desc]:");
            else if (key == 'f') {
                filter_ = (filter_ + 1) % 4;
                rebuild_order();
            } else if (key == 'u') {
                if (columns_page_)
                    --columns_page_;
            } else if (key == 'o')
                ++columns_page_;
            else if (key == '[' || key == ']') {
                if (!c.grids.empty()) {
                    const auto index =
                        shifted(comparison_grid(c).value_or(0), 1, c.grids.size() - 1, key == ']');
                    comparison_grid_ = c.grids[index].name;
                    v.row = v.col = 0;
                }
            } else if (mode_ == Cards) {
                if (const auto grid = comparison_grid(c)) {
                    const auto &d = c.grids[*grid];
                    clamp_pan(v, d);
                    if (key == 'W' || key == 'S' || key == 'A' || key == 'D')
                        move_pan(v, key - 'A' + 'a', d.height, d.width);
                }
            }
            return true;
        }
        if (key == '\t') {
            pause();
            mode_ = List;
            if (!c.grids.empty())
                comparison_grid_ = c.grids[v.grid].name;
            rebuild_order();
            return true;
        }
        if (key == 'n' || key == 'p') {
            pause();
            cycle_case(key == 'n');
            return true;
        }
        if (key == 't') {
            open_history(false);
            return true;
        }
        if (key == 'T') {
            begin_prompt('T', "saved turn number (first matching phase):");
            return true;
        }
        if (key == 'e') {
            open_history(true);
            return true;
        }
        if (key == '{' || key == '}') {
            pause();
            if (key == '}') {
                for (auto i = frame_index() + 1; i < c.frames.size(); ++i)
                    if (!c.frames[i].info.event.empty()) {
                        playback_->seek(selected_, i);
                        break;
                    }
            } else {
                for (auto i = std::min(playback_->position(selected_), c.frames.size()); i > 0; --i)
                    if (!c.frames[i - 1].info.event.empty()) {
                        playback_->seek(selected_, i - 1);
                        break;
                    }
            }
            return true;
        }
        if (key == 'g') {
            begin_prompt('g', "frame number (0 based):");
            return true;
        }
        if (key == 'i' && !c.grids.empty()) {
            begin_prompt('i', "cell row col (0 based):");
            return true;
        }
        if (key == ' ') {
            playback_->toggle(selected_);
            return true;
        }
        if (key == '+' || key == '-') {
            constexpr std::array<int, 7> speeds{1, 2, 5, 10, 20, 50, 100};
            if (key == '+') {
                auto it = std::upper_bound(speeds.begin(), speeds.end(), playback_->fps);
                if (it != speeds.end())
                    playback_->fps = *it;
            } else {
                auto it = std::lower_bound(speeds.begin(), speeds.end(), playback_->fps);
                if (it != speeds.begin())
                    playback_->fps = *--it;
            }
            return true;
        }
        pause();
        if (key == Right || key == 'l')
            playback_->move(selected_, 1, true);
        else if (key == Left || key == 'h')
            playback_->move(selected_, 1, false);
        else if (key == PageDown)
            playback_->move(selected_, config_.page_step, true);
        else if (key == PageUp)
            playback_->move(selected_, config_.page_step, false);
        else if (key == Home)
            playback_->seek(selected_, 0);
        else if (key == End)
            playback_->seek(selected_, playback_->last(selected_));
        if (key == 'j')
            ++v.scalar_page;
        else if (key == 'k' && v.scalar_page)
            --v.scalar_page;
        if (key == 'J')
            ++v.static_page;
        else if (key == 'K' && v.static_page)
            --v.static_page;
        if (!c.grids.empty()) {
            if (key == '[' || key == ']') {
                const auto grid = shifted(v.grid, 1, c.grids.size() - 1, key == ']');
                if (v.grid != grid) {
                    v.grid = grid;
                    v.row = v.col = 0;
                }
            } else if (key == 'w' || key == 's' || key == 'a' || key == 'd') {
                const auto &grid = c.grids[v.grid];
                const auto *peer = linked ? linked->selected_grid() : nullptr;
                if (peer && peer->name == grid.name)
                    sync_pan(*linked, key);
                else
                    move_pan(v, key, grid.height, grid.width);
            } else if (key == 'x')
                v.changed = !v.changed;
        }
        return true;
    }
    Screen render(int width, int height, const Application *peer = nullptr) {
        Screen s(width, height);
        const auto &c = cases_[selected_];
        auto &v = views_[selected_];
        if (!c.grids.empty() && mode_ != Cards)
            clamp_pan(v, c.grids[v.grid]);
        if (width < 40 || height < 12) {
            s.put(0, 0, "Enlarge terminal to at least 41 x 12.");
            s.put(0, 1, "q: quit");
            return s;
        }
        if (mode_ == History && paired_history()) {
            draw_history(s);
            return s;
        }
        const int bottom = height - 2;
        const auto *f = current();
        s.put(0, 0, display_text(c.name) + "  " + validity(c) + "  " + extent(c), {14, -1});
        s.put(0, 1,
              "Final score: " + format(c.evaluation.score, config_.score_options.format) + "  " +
                  (mode_ == Detail && f
                       ? "provisional=" + format(f->score, config_.score_options.format) + "  "
                       : "") +
                  display_text(c.evaluation.message.empty() ? c.diagnostic : c.evaluation.message));
        if (paired_history() && history_help()) {
            const std::vector<std::string> lines{
                "Up/Down or j/k: select a saved Frame. PgUp/PgDn: scroll by one screen.",
                "Home/End: first/last. =: last Frame recorded by both OUTs.",
                "Left/Right or u/o: page the same columns in both panes.",
                "b: select A or B for m details. In details, b switches OUT and Esc returns.",
                "Enter in the table: jump both OUTs. Esc/Tab: close without jumping.",
                "-: missing value or frame. Min/max colors are per OUT.",
                "Turn is omitted when it always equals Frame on both sides."};
            s.put(0, 2, "A/B HISTORY: all scalar history", {14, -1});
            extra_last_ = draw_document(s, lines, extra_page_);
        } else if (mode_ == Help) {
            std::vector<std::string> lines = {"DETAIL: Left/Right h/l: frame   PgUp/PgDn: +/-" +
                                                  std::to_string(config_.page_step),
                                              "Home/End: first/last   g: frame number",
                                              "Space: play/pause (at end, restart)   +/-: speed",
                                              "n/p: next/previous case   Tab: case list",
                                              "j/k: frame scalar page   J/K: case parameter page",
                                              "m: full static + frame scalar values",
                                              "LIST: arrows j/k: select   PgUp/PgDn: screen page",
                                              "Enter: final frame   Tab/Esc: remembered frame",
                                              "/: name filter   s: sort (name, score, number, pN)",
                                              "f: filter all/valid/invalid/errors   v: table/cards",
                                              "u/o: metric columns   m: full final scalar values"};
            if (!c.grids.empty()) {
                lines.push_back("GRID: [/]: grid   wasd: pan   x: changed cells");
                lines.push_back("i: full cell + row/column summaries; z: show/hide summaries");
                lines.push_back("LIST: WASD: pan selected card");
            }
            lines.push_back("t: all scalar history; Left/Right: columns; Enter: jump; m: row details");
            lines.push_back("e: event list; {/}: previous/next event; T: saved turn");
            if (paired_history())
                lines.push_back(
                    "A/B HISTORY: shared Frame and columns; b: focus for m; =: last common Frame");
            lines.push_back("c: split/single; b: other pane; frames always synchronized");
            lines.push_back("A/B: grid, pan, changed cells and scalar pages always linked");
            lines.push_back("One OUT: Y toggles grid + pan linking");
            lines.push_back("r: reload current case; R: reload all; A/B list: s sort, f filter");
            lines.push_back("q: quit   ?: help   Esc: close dialog");
            extra_last_ = draw_document(s, lines, extra_page_);
        } else if (mode_ == History)
            draw_history(s);
        else if (mode_ == Events) {
            const auto count = visible_rows(height);
            const auto start = history_.pos / count * count;
            s.put(0, 2, "Events: Enter jump, m details, Esc close");
            s.put(0, 3, "Frame   Raw     Turn       Phase / Event");
            if (!history_.count)
                s.put(0, 4, "No events recorded");
            for (auto i = start; i < history_.count && i - start < count; ++i) {
                const auto index = history_.events[i];
                const auto &entry = c.frames[index];
                s.put(0, 4 + static_cast<int>(i - start),
                      fit(std::to_string(index), 8) + fit(std::to_string(entry.source_index), 8) +
                          fit(entry.info.turn ? std::to_string(*entry.info.turn) : "-", 11) +
                          entry.info.phase + " / " + entry.info.event,
                      i == history_.pos ? Style{0, 14} : Style{});
            }
        } else if (mode_ == Metrics) {
            if (paired_history() && return_mode_ == History)
                s.put(0, 2,
                      fit(std::string(history_side_ ? "[B]" : "[A]") + "  b other OUT  Esc history", width),
                      {0, 14});
            const bool from_history = return_mode_ == History || return_mode_ == Events;
            const auto index = (return_mode_ == List || return_mode_ == Cards)
                                   ? (c.frames.empty() ? 0 : c.frames.size() - 1)
                               : from_history ? history_.frame()
                                              : frame_index();
            const auto *values = index < c.frames.size() ? &c.frames[index] : nullptr;
            std::vector<std::string> lines;
            if (values) {
                lines.push_back(frame_caption(c, index));
                lines.push_back("Provisional score = " + format(values->score, config_.score_options.format));
                if (!values->info.event.empty())
                    lines.push_back("Event: " + display_text(values->info.event));
                if (!values->action.empty())
                    lines.push_back(display_text(values->action));
            } else if (from_history) {
                lines.push_back("No frame " + std::to_string(index) +
                                " in this OUT. Press b for the other OUT.");
                if (!c.diagnostic.empty())
                    lines.push_back(display_text(c.diagnostic));
            }
            for (bool fixed : {true, false}) {
                if (from_history && !values && !fixed)
                    continue;
                const auto &refs = fixed ? static_refs_ : frame_refs_;
                if (!refs.empty())
                    lines.push_back(fixed ? "Case parameters (static)" : "Frame scalars");
                for (const auto ref : refs) {
                    const auto &def = metric_def(config_, ref);
                    lines.push_back((fixed ? "p" : "") + std::to_string(ref.index + 1) + ": " +
                                    display_text(def.label) + " = " +
                                    format(metric_value(c, values, ref), def.format));
                }
            }
            extra_last_ = draw_document(s, lines, extra_page_);
        } else if (mode_ == Cell) {
            if (f) {
                const auto *g = grid_at(c, *f, v.grid);
                if (g) {
                    std::vector<std::string> lines;
                    lines.push_back("row=" + std::to_string(cell_row_) + " col=" + std::to_string(cell_col_));
                    if (g->composite) {
                        lines.push_back("formatted:");
                        std::istringstream formatted(grid_text(*g, c.grids[v.grid], cell_row_, cell_col_));
                        std::string line;
                        while (std::getline(formatted, line))
                            lines.push_back(display_text(line));
                        if (c.grids[v.grid].options.detail_cells.color_value)
                            lines.push_back("color value: " +
                                            format(cell_value(*g, c.grids[v.grid], cell_row_, cell_col_)));
                    } else {
                        lines.push_back("value: " + (g->characters()
                                                         ? codepoint(g->character_at(cell_row_, cell_col_))
                                                         : format(g->at(cell_row_, cell_col_),
                                                                  c.grids[v.grid].options.format)));
                        if (c.grids[v.grid].options.formatter)
                            lines.push_back("formatted: " +
                                            display_text(c.grids[v.grid].options.formatter(
                                                g->at(cell_row_, cell_col_), cell_row_, cell_col_)));
                    }
                    for (const auto &m : f->markers)
                        if (m.grid.value == v.grid && m.row == cell_row_ && m.col == cell_col_)
                            lines.push_back("marker: " + display_text(m.text));
                    const auto &options = c.grids[v.grid].options;
                    for (bool by_row : {true, false}) {
                        const auto &definitions = by_row ? options.row_summaries : options.col_summaries;
                        const auto &values = by_row ? g->row_summaries : g->col_summaries;
                        const auto count = by_row ? g->height : g->width;
                        const auto index = by_row ? cell_row_ : cell_col_;
                        if (!definitions.empty())
                            lines.push_back(std::string(by_row ? "Row " : "Column ") + std::to_string(index) +
                                            " summaries (whole grid axis)");
                        for (std::size_t metric = 0; metric < definitions.size(); ++metric)
                            lines.push_back(
                                display_text(definitions[metric].label) + " = " +
                                summary_text(values.at(metric * count + index),
                                             definitions[metric].format.value_or(options.format)));
                    }
                    extra_last_ = draw_document(s, lines, extra_page_);
                }
            }
        } else if (mode_ == List || mode_ == Cards) {
            s.put(0, 2,
                  "Cases " + std::to_string(order_.size()) + " filter=" + std::to_string(filter_) +
                      "  search=" + search_ +
                      (mode_ == Cards ? " grid=" + display_text(comparison_grid_) : ""));
            if (order_.empty())
                s.put(0, 4, "No cases match. / clears search; f changes filter.");
            else if (mode_ == List) {
                const auto per = static_cast<std::size_t>(std::max(1, bottom - 4));
                const auto start = (list_pos_ / per) * per;
                const int name_width = std::min(22, width - 28);
                const int fixed = name_width + 28;
                const auto cols = static_cast<std::size_t>(std::max(0, (width - fixed) / 11));
                const auto maxpage = cols && !list_refs_.empty() ? (list_refs_.size() - 1) / cols : 0;
                columns_page_ = std::min(columns_page_, maxpage);
                const auto first = cols * columns_page_;
                if (maxpage)
                    s.put(0, bottom,
                          "Scalar columns" + page_label(columns_page_, maxpage + 1) + "  u/o: page");
                s.put(0, 3,
                      fit("case", name_width) + fit("validity", 8) + fit("extent", 8) + fit("score", 12));
                for (std::size_t j = 0; j < cols && first + j < list_refs_.size(); ++j)
                    s.put(fixed + static_cast<int>(j) * 11, 3,
                          fit(display_text(metric_def(config_, list_refs_[first + j]).label), 10));
                for (std::size_t i = start; i < order_.size() && i < start + per; ++i) {
                    auto id = order_[i];
                    const auto &row = cases_[id];
                    const int y = 4 + static_cast<int>(i - start);
                    const Style selected{id == selected_ ? 0 : -1, id == selected_ ? 7 : -1};
                    s.put(0, y,
                          fit((id == selected_ ? ">" : " ") + display_text(row.name), name_width) +
                              fit(validity(row), 8) +
                              fit(row.complete ? (row.timeline == TimelineKind::Windowed ? "WINDOW" : "FINAL")
                                               : "PARTIAL",
                                  8) +
                              fit(format(row.evaluation.score, config_.score_options.format, 11), 11, true),
                          selected);
                    for (std::size_t j = 0; j < cols && first + j < list_refs_.size(); ++j)
                        s.put(fixed + static_cast<int>(j) * 11, y,
                              fit(format(metric_value(row, row.frames.empty() ? nullptr : &row.frames.back(),
                                                      list_refs_[first + j]),
                                         metric_def(config_, list_refs_[first + j]).format, 10),
                                  10, true),
                              selected);
                }
            } else {
                const int cardheight = card_height(width, height);
                const auto per = static_cast<std::size_t>(std::max(1, (bottom - 3) / cardheight));
                const auto start = (list_pos_ / per) * per;
                for (std::size_t i = start; i < order_.size() && i < start + per; ++i) {
                    const auto id = order_[i];
                    const auto &card = cases_[id];
                    int y = 3 + static_cast<int>(i - start) * cardheight;
                    s.put(0, y,
                          (id == selected_ ? "> " : "  ") + display_text(card.name) + " " + extent(card) +
                              " " + validity(card) +
                              " score=" + format(card.evaluation.score, config_.score_options.format),
                          {14, -1});
                    const int end = y + cardheight;
                    ++y;
                    const int rows = card_scalar_rows(width, height);
                    const auto *last = card.frames.empty() ? nullptr : &card.frames.back();
                    const auto pages =
                        draw_scalars(s, 0, y, width, rows, config_, card, last, list_refs_, columns_page_);
                    if (pages > 1)
                        s.put(width - 26, bottom, "list scalars" + page_label(columns_page_, pages));
                    y += rows;
                    if (card.frames.empty())
                        s.put(0, y, display_text(card.diagnostic));
                    else if (!card.grids.empty()) {
                        ViewState cv{views_[id], 0};
                        cv.frame = card.frames.size() - 1;
                        const auto grid = comparison_grid(card);
                        if (grid) {
                            clamp_pan(views_[id], card.grids[*grid]);
                            cv.row = views_[id].row;
                            cv.col = views_[id].col;
                            draw_grid(s, 0, y, width, end - y, card, card.frames.back(), *grid, cv,
                                      show_summaries_ && card.grids[*grid].options.summaries_in_cards);
                        } else
                            s.put(0, y, "No grid named " + display_text(comparison_grid_));
                    } else if (list_refs_.empty())
                        s.put(0, y, "No scalars selected for list");
                }
            }
        } else {
            int y = 2;
            if (!static_refs_.empty()) {
                const int rows =
                    std::min(scalar_rows(static_refs_.size(), width), std::max(1, (bottom - 5) / 4));
                const auto pages =
                    draw_scalars(s, 0, y + 1, width, rows, config_, c, f, static_refs_, v.static_page);
                s.put(0, y,
                      "Case parameters" + page_label(v.static_page, pages) + (pages > 1 ? "  J/K: page" : ""),
                      {14, -1});
                y += 1 + rows;
            }
            if (f) {
                s.put(0, y++,
                      frame_caption(c, frame_index()) + "  " + (playing() ? "PLAY " : "PAUSE ") +
                          std::to_string(playback_->fps) + " fps");
                // Align both grids and keep the same scalar fields on each page.
                if (has_annotation() || (peer && peer->has_annotation()))
                    s.put(0, y++,
                          (f->info.event.empty() ? "" : "Event: " + f->info.event + "  ") + f->action);
                if (!frame_refs_.empty()) {
                    const int available = std::max(0, bottom - y - 1);
                    const int reserve = std::min(std::max(0, available - 1),
                                                 std::max(grid_reserve(), peer ? peer->grid_reserve() : 0));
                    const int rows = std::min(scalar_rows(frame_refs_.size(), width), available - reserve);
                    const auto pages =
                        draw_scalars(s, 0, y + 1, width, rows, config_, c, f, frame_refs_, v.scalar_page);
                    s.put(0, y,
                          "Frame scalars" + page_label(v.scalar_page, pages) +
                              (pages > 1 ? "  j/k: page" : ""),
                          {14, -1});
                    y += 1 + rows;
                }
                if (!c.grids.empty() && y < bottom) {
                    s.put(0, y++,
                          "Grid " + display_text(c.grids[v.grid].name) + "  [/]: switch  wasd: pan" +
                              (c.grids[v.grid].options.row_summaries.empty() &&
                                       c.grids[v.grid].options.col_summaries.empty()
                                   ? ""
                               : show_summaries_ ? "  z summaries:on"
                                                 : "  z summaries:off"));
                    draw_grid(s, 0, y, width, bottom - y, c, *f, v.grid, view(), show_summaries_);
                } else if (!c.grids.empty())
                    s.put(0, bottom, "Enlarge terminal to view grid");
            } else
                s.put(0, y, display_text(c.diagnostic));
        }
        if (!status_.empty())
            s.put(0, bottom, display_text(status_), {9, -1});
        if (prompt_action_)
            s.put(0, height - 1, fit(prompt_ + " " + entry_ + "_", width), {14, -1});
        else
            s.put(0, height - 1,
                  mode_ == Detail ? "h/l frame  PgUp/Dn jump  Space play  Tab cases  ? help  q quit"
                  : mode_ == List || mode_ == Cards
                      ? "Enter final  Tab resume  v table/cards  / search  s sort  ? "
                        "help"
                  : mode_ == History ? "Enter jump  m values  Left/Right columns  j/k rows  Esc close"
                                     : "Esc: close  j/k: line  PgUp/Dn: page  Home/End  q: quit");
        return s;
    }
};
// Integer score differences can need 65 bits (uint64 max minus int64 min).
// Keep those bits exact without compiler-specific integer types.
struct ScoreDifference {
    bool negative = false, high = false;
    std::uint64_t low = 0;
    std::optional<long double> floating;
    static ScoreDifference between(Value a, Value b) {
        ScoreDifference out;
        if (std::holds_alternative<double>(a) || std::holds_alternative<double>(b)) {
            const auto real = [](Value v) {
                return std::visit(
                    [](auto n) -> long double {
                        if constexpr (std::is_same_v<decltype(n), std::monostate>)
                            return 0;
                        else
                            return static_cast<long double>(n);
                    },
                    v);
            };
            out.floating = real(b) - real(a);
            return out;
        }
        const auto magnitude = [](Value v) -> std::pair<bool, std::uint64_t> {
            return std::visit(
                [](auto n) -> std::pair<bool, std::uint64_t> {
                    using T = decltype(n);
                    if constexpr (std::is_same_v<T, std::int64_t>) {
                        if (n < 0)
                            return {true, static_cast<std::uint64_t>(-(n + 1)) + 1};
                        return {false, static_cast<std::uint64_t>(n)};
                    } else if constexpr (std::is_same_v<T, std::uint64_t> || std::is_same_v<T, bool>)
                        return {false, static_cast<std::uint64_t>(n)};
                    else
                        return {};
                },
                v);
        };
        const auto [an, av] = magnitude(a);
        const auto [bn, bv] = magnitude(b);
        if (an != bn) {
            out.low = av + bv;
            out.high = out.low < av;
            out.negative = bn;
        } else {
            out.low = av < bv ? bv - av : av - bv;
            out.negative = bn ? bv > av : bv < av;
        }
        if (!out.high && !out.low)
            out.negative = false;
        return out;
    }
    int compare_real(long double value) const {
        if (negative != (value < 0))
            return negative ? -1 : 1;
        const auto abs = std::fabs(value);
        int cmp = 0;
        if (abs >= std::ldexp(1.0L, 65))
            cmp = -1;
        else {
            const bool other_high = abs >= std::ldexp(1.0L, 64);
            const auto remainder = other_high ? abs - std::ldexp(1.0L, 64) : abs;
            const auto other_low = static_cast<std::uint64_t>(remainder);
            cmp = high != other_high                  ? (high ? 1 : -1)
                  : low != other_low                  ? (low > other_low ? 1 : -1)
                  : remainder > std::floor(remainder) ? -1
                                                      : 0;
        }
        return negative ? -cmp : cmp;
    }
    int compare_to(const ScoreDifference &other) const {
        if (floating && other.floating)
            return *floating < *other.floating ? -1 : *floating > *other.floating ? 1 : 0;
        if (floating)
            return -other.compare_real(*floating);
        if (other.floating)
            return compare_real(*other.floating);
        if (negative != other.negative)
            return negative ? -1 : 1;
        const int cmp = high != other.high ? (high ? 1 : -1) : low < other.low ? -1 : low > other.low ? 1 : 0;
        return negative ? -cmp : cmp;
    }
    std::string text() const {
        if (floating) {
            std::ostringstream out;
            out.imbue(std::locale::classic());
            out << std::setprecision(12) << *floating;
            return out.str();
        }
        std::string out;
        auto value = low;
        bool carry = high;
        do {
            auto quotient = value / 10;
            auto digit = value % 10;
            if (carry) {
                quotient += UINT64_MAX / 10;
                digit += UINT64_MAX % 10 + 1;
                if (digit >= 10) {
                    ++quotient;
                    digit -= 10;
                }
            }
            out += static_cast<char>('0' + digit);
            value = quotient;
            carry = false;
        } while (value);
        if (negative)
            out += '-';
        std::reverse(out.begin(), out.end());
        return out;
    }
};
// A/B always links matching grids. Two views of one OUT can be linked with Y.
class Workbench {
    const AppConfig &config_;
    std::vector<CaseData> &a_, &b_;
    std::shared_ptr<Playback> playback_;
    std::array<std::unique_ptr<Application>, 2> panes_;
    const bool ab_;
    bool split_, link_views_, listing_ = false;
    enum class Dialog { None, Help, Details } dialog_ = Dialog::None;
    std::size_t dialog_offset_ = 0, dialog_last_ = 0;
    std::size_t active_ = 0;
    std::vector<std::size_t> order_;
    std::size_t list_pos_ = 0, columns_ = 0;
    int filter_ = 0;
    std::string query_, sort_ = "name", status_, input_;
    bool descending_ = false;
    char prompt_ = 0;
    enum class ColumnSource { Shared, A, B };
    struct ListColumn {
        MetricRef metric;
        ColumnSource source;
    };
    std::vector<ListColumn> list_columns_;
    void refresh_list_columns() {
        list_columns_.clear();
        for (bool fixed : {true, false}) {
            const auto &defs = fixed ? config_.static_metrics : config_.metrics;
            for (std::size_t i = 0; i < defs.size(); ++i) {
                if (!defs[i].show_in_list)
                    continue;
                const MetricRef ref{fixed, i};
                bool separate = !fixed;
                if (fixed && ab_)
                    for (std::size_t row = 0; row < a_.size(); ++row) {
                        const auto left = metric_value(a_[row], nullptr, ref);
                        const auto right = metric_value(b_[row], nullptr, ref);
                        if ((left.index() == 0) != (right.index() == 0) || compare(left, right) != 0) {
                            separate = true;
                            break;
                        }
                    }
                list_columns_.push_back({ref, separate ? ColumnSource::A : ColumnSource::Shared});
                if (separate)
                    list_columns_.push_back({ref, ColumnSource::B});
            }
        }
    }
    std::vector<CaseData> &data(std::size_t pane) { return pane == 0 || !ab_ ? a_ : b_; }
    static bool valid(const CaseData &c) {
        return !c.failed && c.complete && c.evaluation.validity == Evaluation::Validity::Valid &&
               !missing(c.evaluation.score);
    }
    int winner(std::size_t i) const {
        if (!valid(a_[i]) || !valid(b_[i]))
            return 0;
        const int cmp = compare(b_[i].evaluation.score, a_[i].evaluation.score);
        return config_.score_options.larger_is_better ? cmp : -cmp; // positive: B wins
    }
    ScoreDifference delta(std::size_t i) const {
        return ScoreDifference::between(a_[i].evaluation.score, b_[i].evaluation.score);
    }
    std::string delta_text(std::size_t i) const {
        return valid(a_[i]) && valid(b_[i]) ? delta(i).text() : "-";
    }
    void rebuild() {
        const auto selected = panes_[active_]->selected();
        order_.clear();
        for (std::size_t i = 0; i < a_.size(); ++i) {
            if (display_text(a_[i].name).find(query_) == std::string::npos)
                continue;
            if (filter_ == 1 && winner(i) >= 0)
                continue;
            if (filter_ == 2 && winner(i) <= 0)
                continue;
            if (filter_ == 3 && valid(a_[i]) && valid(b_[i]))
                continue;
            order_.push_back(i);
        }
        std::stable_sort(order_.begin(), order_.end(), [&](auto i, auto j) {
            int cmp = 0;
            if (sort_ == "name")
                cmp = byte_less(a_[i].name, a_[j].name) ? -1 : byte_less(a_[j].name, a_[i].name) ? 1 : 0;
            else if (sort_ == "diff") {
                const bool vi = valid(a_[i]) && valid(b_[i]), vj = valid(a_[j]) && valid(b_[j]);
                if (vi != vj)
                    return vi;
                cmp = vi ? delta(i).compare_to(delta(j)) : 0;
            } else {
                const auto &v = sort_ == "a" ? a_ : b_;
                if (valid(v[i]) != valid(v[j]))
                    return valid(v[i]);
                cmp = compare(v[i].evaluation.score, v[j].evaluation.score);
            }
            return cmp ? (descending_ ? cmp > 0 : cmp < 0) : byte_less(a_[i].name, a_[j].name);
        });
        auto it = std::find(order_.begin(), order_.end(), selected);
        list_pos_ = it == order_.end() ? 0 : static_cast<std::size_t>(it - order_.begin());
        if (!order_.empty())
            select(order_[list_pos_]);
    }
    void select(std::size_t i) {
        for (auto &pane : panes_)
            pane->select(i);
        if (link_views_)
            sync_grid();
    }
    void sync_grid(bool reset_pan = false) {
        auto &active = *panes_[active_];
        auto &other = *panes_[1 - active_];
        const auto &source = data(active_)[active.selected()].grids;
        const auto &target = data(1 - active_)[other.selected()].grids;
        if (source.empty())
            return;
        const auto view = active.view();
        const auto &name = source[view.grid].name;
        auto v = other.view();
        if (ab_ && !reset_pan && !target.empty() && target[v.grid].name == name) {
            active.sync_pan(other);
            return;
        }
        const auto it =
            std::find_if(target.begin(), target.end(), [&](const auto &g) { return g.name == name; });
        if (it == target.end()) {
            status_ = "Other pane has no grid named " + name;
            return;
        }
        v.grid = static_cast<std::size_t>(it - target.begin());
        v.row = view.row;
        v.col = view.col;
        other.set_view(v);
    }

  public:
    struct SavedPane {
        std::string grid;
        PaneState view;
    };
    struct Saved {
        Playback::Saved timeline;
        std::array<std::map<std::string, SavedPane>, 2> panes;
    };
    Workbench(const AppConfig &config, std::vector<CaseData> &a, std::vector<CaseData> &b)
        : config_(config), a_(a), b_(b), playback_(std::make_shared<Playback>(config.fps, a, b)),
          ab_(!b.empty()), split_(ab_), link_views_(ab_) {
        for (std::size_t i = 0; i < 2; ++i) {
            panes_[i] = std::make_unique<Application>(config_, data(i), playback_);
            if (ab_)
                panes_[i]->set_history_peer(data(1 - i), i);
        }
        refresh_list_columns();
        if (ab_)
            rebuild();
    }
    std::size_t selected() const { return panes_[active_]->selected(); }
    ViewState view(int side) const { return panes_.at(static_cast<std::size_t>(side))->view(); }
    bool can_reload() const {
        return !prompt_ && dialog_ == Dialog::None && (listing_ || panes_[active_]->can_reload());
    }
    void status(std::string value) { status_ = std::move(value); }
    void pause() { playback_->playing = false; }
    Saved save() const {
        Saved out;
        out.timeline = playback_->save(a_);
        for (std::size_t side = 0; side < 2; ++side) {
            const auto &cases = side == 0 || !ab_ ? a_ : b_;
            const auto &views = panes_[side]->saved_views();
            for (std::size_t i = 0; i < cases.size(); ++i)
                out.panes[side].emplace(
                    cases[i].name,
                    SavedPane{cases[i].grids.empty() ? "" : cases[i].grids[views[i].grid].name, views[i]});
        }
        return out;
    }
    void restore(const Saved &saved, const std::string &name) {
        playback_->reset(a_, b_, saved.timeline);
        const auto selected_it =
            std::find_if(a_.begin(), a_.end(), [&](const auto &c) { return c.name == name; });
        const auto selected_index =
            selected_it == a_.end() ? 0 : static_cast<std::size_t>(selected_it - a_.begin());
        for (std::size_t side = 0; side < 2; ++side) {
            const auto &cases = data(side);
            std::vector<PaneState> views;
            views.reserve(cases.size());
            for (const auto &c : cases) {
                PaneState view;
                if (const auto it = saved.panes[side].find(c.name); it != saved.panes[side].end()) {
                    view = it->second.view;
                    const auto g = std::find_if(c.grids.begin(), c.grids.end(),
                                                [&](const auto &d) { return d.name == it->second.grid; });
                    view.grid = g == c.grids.end() ? 0 : static_cast<std::size_t>(g - c.grids.begin());
                }
                views.push_back(view);
            }
            panes_[side]->refresh(std::move(views), selected_index);
        }
        select(selected());
        refresh_list_columns();
        if (ab_)
            rebuild();
    }
    void tick() { panes_[active_]->tick(); }
    bool key(int key, int height, int width) {
        if (!key || key == Resize)
            return true;
        status_.clear();
        if (prompt_) {
            if (key == Escape)
                prompt_ = 0;
            else if (key == 8 && !input_.empty())
                input_.pop_back();
            else if (key == '\n') {
                if (prompt_ == '/')
                    query_ = input_;
                else {
                    std::istringstream in(input_);
                    std::string name, direction, extra;
                    in >> name >> direction;
                    if ((name != "name" && name != "a" && name != "b" && name != "diff") ||
                        (direction != "" && direction != "asc" && direction != "desc") || (in >> extra)) {
                        status_ = "Sort: name/a/b/diff [asc/desc]";
                        prompt_ = 0;
                        return true;
                    }
                    sort_ = name;
                    descending_ = direction.empty()
                                      ? (name == "diff" || ((name == "a" || name == "b") &&
                                                            config_.score_options.larger_is_better))
                                      : direction == "desc";
                }
                rebuild();
                prompt_ = 0;
            } else if (key >= 32 && key < 127 && input_.size() < 1000)
                input_ += static_cast<char>(key);
            return true;
        }
        if (listing_) {
            if (key == 'q' || key == 3)
                return false;
            if (dialog_ != Dialog::None) {
                if (key == Escape || key == '\t' || key == '\n' || key == 'm' || key == '?')
                    dialog_ = Dialog::None;
                else
                    scroll_document(key, height, dialog_offset_, dialog_last_);
                return true;
            }
            if (key == '?' || (key == 'm' && !order_.empty())) {
                dialog_ = key == '?' ? Dialog::Help : Dialog::Details;
                dialog_offset_ = 0;
                return true;
            }
            if (key == '\n' && order_.empty())
                return true;
            if (key == '\t' || key == Escape || key == '\n') {
                listing_ = false;
                if (key == '\n')
                    playback_->seek(selected(), playback_->last(selected()));
            } else if (key == '/' || key == 's') {
                prompt_ = static_cast<char>(key);
                input_.clear();
            } else if (key == 'f') {
                filter_ = (filter_ + 1) % 4;
                rebuild();
            } else if (key == 'u' && columns_)
                --columns_;
            else if (key == 'o')
                ++columns_;
            else if (!order_.empty()) {
                const auto page = static_cast<std::size_t>(std::max(1, height - 5));
                if (key == Home)
                    list_pos_ = 0;
                else if (key == End)
                    list_pos_ = order_.size() - 1;
                else if (key == Down || key == 'j' || key == PageDown)
                    list_pos_ = shifted(list_pos_, key == PageDown ? page : 1, order_.size() - 1, true);
                else if (key == Up || key == 'k' || key == PageUp)
                    list_pos_ = shifted(list_pos_, key == PageUp ? page : 1, order_.size() - 1, false);
                select(order_[list_pos_]);
            }
            return true;
        }
        if (key == 'z' && panes_[active_]->summary_mode()) {
            const auto visible = !panes_[active_]->summaries_visible();
            for (auto &pane : panes_)
                pane->show_summaries(visible);
            return true;
        }
        if (ab_ && key == 'b' && panes_[active_]->history_focus()) {
            panes_[active_]->transfer_history(*panes_[1 - active_]);
            active_ = 1 - active_;
            return true;
        }
        if (panes_[active_]->detail_mode()) {
            if (key == 'c') {
                split_ = !split_;
                pause();
                return true;
            }
            if (key == 'b') {
                active_ = 1 - active_;
                pause();
                return true;
            }
            if (key == 'Y') {
                if (ab_)
                    return true;
                link_views_ = !link_views_;
                pause();
                if (link_views_)
                    sync_grid();
                return true;
            }
            if (ab_ && key == '\t') {
                listing_ = true;
                pause();
                rebuild();
                return true;
            }
            if (ab_ && (key == 'n' || key == 'p')) {
                rebuild();
                if (!order_.empty()) {
                    list_pos_ = shifted(list_pos_, 1, order_.size() - 1, key == 'n');
                    select(order_[list_pos_]);
                }
                return true;
            }
        }
        const auto old_case = selected();
        const bool was_detail = panes_[active_]->detail_mode();
        const bool dual = split_ && width >= 83 && height >= 13 && was_detail;
        const int left_width = (width - 1) / 2;
        const int pane_width = dual ? (active_ && !ab_ ? width - left_width - 1 : left_width) : width;
        auto &active = *panes_[active_];
        auto &other = *panes_[1 - active_];
        const auto old_grid = active.view().grid;
        const bool header = (split_ || ab_) && !active.full_history_screen();
        const bool result = active.key(key, std::max(1, height - (header ? 1 : 0)), pane_width,
                                       link_views_ ? &other : nullptr);
        if (selected() != old_case)
            select(selected());
        else if (link_views_ && was_detail && (key == '[' || key == ']'))
            sync_grid(active.view().grid != old_grid);
        else if (link_views_ && !ab_ && !was_detail && active.detail_mode())
            sync_grid();
        if (ab_ && active.detail_mode())
            other.sync_controls_from(active);
        return result;
    }
    Screen render(int width, int height) {
        if (listing_) {
            Screen out(width, height);
            const std::array<std::string, 4> filters{"all", "A wins", "B wins", "invalid/unknown/error"};
            out.put(0, 0,
                    "A/B cases  filter=" + filters[static_cast<std::size_t>(filter_)] + "  sort=" + sort_ +
                        (descending_ ? " desc" : " asc") + "  search=" + query_);
            if (dialog_ != Dialog::None) {
                std::vector<std::string> lines;
                if (dialog_ == Dialog::Help) {
                    lines = {
                        "A/B CASES",
                        "Enter: both final frames; Tab/Esc: resume",
                        "j/k, arrows: select; PgUp/PgDn: page; Home/End: first/last",
                        "/: case name filter; f: all/A wins/B wins/invalid",
                        "s: name/a/b/diff [asc/desc]",
                        "Default: name ascending; a/b best score first; diff descending (B-A)",
                        "m: full final scores, difference and all scalar values",
                        "u/o: scalar columns; r: reload this case; R: reload all",
                        "DETAIL: b: focus; c: split/single; [/] and wasd: both grids",
                        "HISTORY: shared Frame; Left/Right: both sets of columns; b: focus for m details",
                        "All frame moves and jumps are synchronized; shorter histories hold their last frame",
                        "q: quit; Esc: close"};
                } else {
                    const auto i = selected();
                    lines.push_back(display_text(a_[i].name));
                    lines.push_back("B-A = " + delta_text(i));
                    lines.push_back(std::string("Winner = ") + (!valid(a_[i]) || !valid(b_[i]) ? "-"
                                                                : winner(i) > 0                ? "B"
                                                                : winner(i) < 0                ? "A"
                                                                                               : "tie"));
                    for (std::size_t side = 0; side < 2; ++side) {
                        const auto &c = side ? b_[i] : a_[i];
                        lines.push_back(std::string(side ? "B" : "A") + ": " + validity(c) + " " + extent(c));
                        lines.push_back("Final score = " +
                                        format(c.evaluation.score, config_.score_options.format));
                        if (!c.evaluation.message.empty())
                            lines.push_back(display_text(c.evaluation.message));
                        if (!c.diagnostic.empty())
                            lines.push_back(display_text(c.diagnostic));
                        for (bool fixed : {true, false}) {
                            const auto &defs = fixed ? config_.static_metrics : config_.metrics;
                            if (!defs.empty())
                                lines.push_back(fixed ? "Case parameters (static)" : "Final frame scalars");
                            for (std::size_t n = 0; n < defs.size(); ++n) {
                                lines.push_back(
                                    (fixed ? "p" : "") + std::to_string(n + 1) + ": " +
                                    display_text(defs[n].label) + " = " +
                                    format(metric_value(c, c.frames.empty() ? nullptr : &c.frames.back(),
                                                        {fixed, n}),
                                           defs[n].format));
                            }
                        }
                    }
                }
                dialog_last_ = draw_document(out, lines, dialog_offset_);
                out.put(0, height - 1, "Esc: close  j/k: line  PgUp/Dn: page  Home/End");
                return out;
            }
            out.put(0, 1,
                    "Enter finals  Tab resume  m values  ? help  / search  s sort  f filter  r/R reload");
            const std::size_t metric_cols = static_cast<std::size_t>(std::max(0, (width - 79) / 22));
            const std::size_t total = list_columns_.size();
            if (metric_cols)
                columns_ = std::min(columns_, total ? (total - 1) / metric_cols : 0);
            else
                columns_ = 0;
            std::string header = fit("Case", 19) + fit("A/B state", 10) + fit("Score A", 14) +
                                 fit("Score B", 14) + fit("B-A", 15) + fit("Winner", 7);
            for (std::size_t k = 0; k < metric_cols && columns_ * metric_cols + k < total; ++k) {
                const auto j = columns_ * metric_cols + k;
                const auto &column = list_columns_[j];
                const auto prefix = column.source == ColumnSource::Shared ? ""
                                    : column.source == ColumnSource::B    ? "B:"
                                                                          : "A:";
                header += fit(prefix + metric_def(config_, column.metric).label, 22);
            }
            out.put(0, 2, header);
            const auto page = static_cast<std::size_t>(std::max(1, height - 5));
            const auto start = list_pos_ / page * page;
            if (order_.empty())
                out.put(0, 3, "No cases match");
            for (auto k = start; k < order_.size() && k - start < page; ++k) {
                const auto i = order_[k];
                const auto state = [](const CaseData &c) {
                    return c.failed                                                 ? "ERR"
                           : c.evaluation.validity == Evaluation::Validity::Invalid ? "INV"
                           : valid(c)                                               ? "OK"
                                                                                    : "UNK";
                };
                const std::string win = !valid(a_[i]) || !valid(b_[i]) ? "-"
                                        : winner(i) > 0                ? "B"
                                        : winner(i) < 0                ? "A"
                                                                       : "tie";
                std::string line = fit(a_[i].name, 19) +
                                   fit(std::string(state(a_[i])) + "/" + state(b_[i]), 10) +
                                   fit(format(a_[i].evaluation.score, config_.score_options.format), 14) +
                                   fit(format(b_[i].evaluation.score, config_.score_options.format), 14) +
                                   fit(delta_text(i), 15) + fit(win, 7);
                for (std::size_t n = 0; n < metric_cols && columns_ * metric_cols + n < total; ++n) {
                    const auto j = columns_ * metric_cols + n;
                    const auto &column = list_columns_[j];
                    const auto ref = column.metric;
                    const auto &c = column.source == ColumnSource::B ? b_[i] : a_[i];
                    const auto value = metric_value(c, c.frames.empty() ? nullptr : &c.frames.back(), ref);
                    line += fit(format(value, metric_def(config_, ref).format), 22);
                }
                out.put(0, 3 + static_cast<int>(k - start), line, k == list_pos_ ? Style{0, 14} : Style{});
            }
            if (!status_.empty())
                out.put(0, height - 2, status_, {9, -1});
            out.put(0, height - 1,
                    prompt_ ? std::string(prompt_ == '/' ? "Search: " : "Sort name/a/b/diff [asc/desc]: ") +
                                  input_ + "_"
                            : "q quit; scores/differences are formal results; - excludes invalid results");
            return out;
        }
        if ((!split_ && !ab_) || panes_[active_]->full_history_screen()) {
            auto out = panes_[active_]->render(width, height);
            if (!status_.empty())
                out.put(0, height - 2, status_, {9, -1});
            return out;
        }
        Screen out(width, height);
        const bool dual = split_ && width >= 83 && height >= 13 && panes_[active_]->detail_mode();
        if (dual) {
            const int left = (width - 1) / 2;
            // One extra column can fit another scalar or grid cell in only one pane.
            const int right = ab_ ? left : width - left - 1;
            out.blit(panes_[0]->render(left, height - 1, ab_ ? panes_[1].get() : nullptr), 0, 1);
            out.blit(panes_[1]->render(right, height - 1, ab_ ? panes_[0].get() : nullptr), left + 1, 1);
            for (int y = 1; y < height; ++y)
                out.put(left, y, "|");
        } else
            out.blit(panes_[active_]->render(width, std::max(1, height - 1)), 0, 1);
        // Drawing can clamp a page after a resize, including when the other pane is hidden.
        if (ab_ && panes_[active_]->detail_mode()) {
            const auto source = dual && data(active_)[selected()].frames.empty() ? 1 - active_ : active_;
            panes_[1 - source]->sync_controls_from(*panes_[source]);
        }
        out.put(0, 0,
                std::string(ab_ ? "A/B" : "Two views") + "  Frame " +
                    std::to_string(playback_->position(selected())) + "/" +
                    std::to_string(playback_->last(selected())) + "  focus=" +
                    (active_ ? "B/right" : "A/left") + "  grid=" + (link_views_ ? "linked" : "independent") +
                    "  pan=" + (link_views_ ? "linked" : "independent") +
                    (panes_[active_]->detail_mode() ? (dual ? "  b focus  c single" : "  b switch  c split")
                                                    : ""),
                {0, 14});
        if (!status_.empty())
            out.put(0, height - 2, status_, {9, -1});
        return out;
    }
};
inline void dump(const AppConfig &config, std::vector<CaseData> &cases) {
    for (const auto &c : cases) {
        std::cout << "CASE\t" << display_text(c.name) << '\t' << validity(c) << '\t' << extent(c) << '\t'
                  << format(c.evaluation.score, config.score_options.format) << '\t' << c.frames.size()
                  << '\t' << display_text(c.diagnostic.empty() ? c.evaluation.message : c.diagnostic) << '\n';
    }
    Application app(config, cases);
    std::cout << app.render(config.width ? config.width : 100, config.height ? config.height : 30).plain();
}
} // namespace ahcvis::detail
namespace ahcvis {
// Headless construction is also useful in tests; build_case is identical to UI
// use.

template <class Build>
detail::CaseData load_case(const AppConfig &config, const detail::CaseFiles &file, Build &build,
                           detail::Budget &budget) {
    const auto before = budget.used;
    budget.add(sizeof(detail::CaseData) + file.name.size());
    detail::CaseData data;
    data.name = file.name;
    try {
        std::ifstream in(file.input, std::ios::binary), out(file.output, std::ios::binary);
        if (!in)
            throw std::runtime_error("cannot open IN: " + detail::path_text(file.input));
        if (!out)
            throw std::runtime_error("cannot open OUT: " + detail::path_text(file.output));
        Recorder rec(config, data, budget);
        build(in, out, rec);
        if (data.frames.empty())
            throw std::runtime_error("no frames recorded");
        if (data.frames.back().source_index + 1 != data.observations)
            throw std::logic_error("last observation skipped: record it with FrameInfo.final=true");
        data.complete = true;
    } catch (const detail::MemoryLimit &e) {
        throw detail::MemoryLimit(detail::display_text(data.name) +
                                  " frame=" + std::to_string(data.frames.size()) + ": " + e.what());
    } catch (const detail::Cancelled &) {
        throw;
    } catch (const std::bad_alloc &) {
        throw;
    } catch (const detail::Rejected &e) {
        data.complete = false;
        data.evaluation = Evaluation::invalid(e.what());
        data.diagnostic = e.what();
    } catch (const std::exception &e) {
        data.complete = false;
        data.failed = true;
        data.evaluation = Evaluation::unknown();
        data.diagnostic = e.what();
    }
    data.memory_bytes = budget.used - before;
    return data;
}
struct LoadedCases {
    std::vector<detail::CaseData> a, b;
    std::size_t bytes() const {
        std::size_t result = 0;
        for (const auto *cases : {&a, &b})
            for (const auto &c : *cases)
                result = detail::sum_bytes(result, c.memory_bytes);
        return result;
    }
    void layout(const detail::Options &options) {
        std::vector<detail::CaseData *> pointers;
        for (auto *cases : {&a, &b})
            for (auto &c : *cases)
                pointers.push_back(&c);
        detail::finalize_layout(pointers, options);
    }
};
template <class Build>
LoadedCases load_comparison(const AppConfig &config, const detail::Options &options, Build &build,
                            std::size_t retained_bytes = 0) {
    auto files = detail::candidates(options);
    std::map<std::string, detail::CaseFiles> second;
    if (!options.output_b.empty()) {
        auto other = options;
        other.output = options.output_b;
        other.output_b.clear();
        for (auto &f : detail::candidates(other))
            second.emplace(f.name, std::move(f));
        const auto previous = files.size();
        std::erase_if(files, [&](const auto &f) { return !second.contains(f.name); });
        std::cerr << "A/B matched=" << files.size() << " A-only=" << previous - files.size()
                  << " B-only=" << second.size() - files.size() << '\n';
        if (files.empty())
            throw std::invalid_argument("no matching A/B cases");
    }
    detail::Budget budget{retained_bytes, detail::product(config.memory_mib, 1024 * 1024)};
    LoadedCases result;
    result.a.reserve(files.size());
    if (!options.output_b.empty())
        result.b.reserve(files.size());
    for (const auto &f : files) {
        result.a.push_back(load_case(config, f, build, budget));
        if (!options.output_b.empty())
            result.b.push_back(load_case(config, second.at(f.name), build, budget));
        std::cerr << "loaded " << result.a.size() << "/" << files.size() << " "
                  << detail::display_text(f.name) << " frames=" << result.a.back().frames.size()
                  << " saved=" << budget.used << " bytes\n";
    }
    result.layout(options);
    return result;
}
template <class Build>
std::vector<detail::CaseData> load_cases(const AppConfig &config, const detail::Options &options,
                                         Build &&build) {
    return load_comparison(config, options, build).a;
}
template <class Build> int run(int argc, char **argv, AppConfig config, Build &&build) {
    detail::Options options;
    std::optional<detail::Utf8Output> encoding;
    try {
        encoding.emplace();
        options = detail::parse_options(detail::arguments(argc, argv), config);
    } catch (const std::exception &e) {
        std::cerr << e.what() << '\n';
        return 2;
    }
    if (options.help) {
        std::cout << "viewer IN OUT_A [OUT_B] [--case NAME] [--page-step N] [--memory-mib N]\n"
                     "  [--save-every N] (default 1; first/last/events retained)\n"
                     "  [--width N] [--height N] [--cell-width N] [--cell-height N]\n"
                     "  [--grid-lines|--no-grid-lines] [--fps N] [--dump]\n"
                     "  [--ambiguous-width 1|2] (default 1; match your terminal)\n"
                     "--dump: build all histories and print final summaries without a "
                     "terminal.\n";
        return 0;
    }
    const detail::TextWidthScope text_width(config.ambiguous_width);
    std::unique_ptr<detail::Terminal> terminal;
    detail::interrupted = 0;
    if (!options.dump) {
        try {
            terminal = std::make_unique<detail::Terminal>();
        } catch (const std::exception &e) {
            std::cerr << e.what() << '\n';
            return 4;
        }
    }
    try {
        detail::HeadlessInterrupt interrupt_scope(options.dump);
        auto cases = load_comparison(config, options, build);
        if (options.dump) {
            detail::dump(config, cases.a);
            if (!cases.b.empty()) {
                std::cout << "OUT_B\n";
                detail::dump(config, cases.b);
                detail::Workbench comparison(config, cases.a, cases.b);
                comparison.key('\t', 30, 120);
                std::cout << comparison
                                 .render(config.width ? config.width : 120,
                                         config.height ? config.height : 30)
                                 .plain();
            }
        } else {
            detail::Workbench app(config, cases.a, cases.b);
            detail::Painter painter;
            while (!detail::interrupted) {
                auto [w, h] = terminal->size();
                if (!w)
                    w = config.width ? config.width : 100;
                if (!h)
                    h = config.height ? config.height : 30;
                if (config.width)
                    w = std::min(w, config.width);
                if (config.height)
                    h = std::min(h, config.height);
                // Leave the last physical column unused to avoid auto-wrap/scroll.
                w = std::clamp(w - 1, 1, 10000);
                h = std::clamp(h, 1, 10000);
                app.tick();
                painter.draw(app.render(w, h));
                const auto key = terminal->read_key(34);
                if ((key == 'r' || key == 'R') && app.can_reload()) {
                    app.pause();
                    const auto selected = app.selected();
                    const auto name = cases.a[selected].name;
                    const auto views = app.save();
                    auto request = options;
                    if (key == 'r')
                        request.only_case = name;
                    std::optional<LoadedCases> fresh;
                    try {
                        fresh = load_comparison(config, request, build, cases.bytes());
                        for (std::size_t side = 0; side < 2; ++side)
                            for (const auto &c : side ? fresh->b : fresh->a)
                                if (c.failed)
                                    throw std::runtime_error(std::string(side ? "OUT_B " : "OUT_A ") +
                                                             c.name + ": " + c.diagnostic);
                    } catch (const detail::Cancelled &) {
                        throw;
                    } catch (const std::exception &e) {
                        fresh.reset();
                        app.status(std::string("Reload failed; showing PREVIOUS results: ") + e.what());
                    }
                    if (fresh) {
                        if (key == 'r') {
                            cases.a[selected] = std::move(fresh->a.front());
                            if (!cases.b.empty())
                                cases.b[selected] = std::move(fresh->b.front());
                        } else
                            cases = std::move(*fresh);
                        cases.layout(options);
                        app.restore(views, name);
                        app.status("Reloaded " + std::string(key == 'r' ? name : "all cases"));
                    }
                    painter = detail::Painter{};
                } else if (!app.key(key, h, w))
                    break;
            }
            if (detail::interrupted)
                return 130;
        }
        const auto bad = [](const auto &list) {
            return std::any_of(list.begin(), list.end(), [](const auto &c) {
                return c.failed || c.evaluation.validity == Evaluation::Validity::Invalid;
            });
        };
        return bad(cases.a) || bad(cases.b) ? 1 : 0;
    } catch (const detail::Cancelled &) {
        return 130;
    } catch (const detail::MemoryLimit &e) {
        terminal.reset();
        std::cerr << e.what() << '\n';
        return 3;
    } catch (const std::bad_alloc &) {
        terminal.reset();
        std::cerr << "memory allocation failed\n";
        return 3;
    } catch (const std::exception &e) {
        terminal.reset();
        std::cerr << e.what() << '\n';
        return 2;
    }
}

} // namespace ahcvis
