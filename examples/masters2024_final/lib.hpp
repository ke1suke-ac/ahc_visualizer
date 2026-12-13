#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <compare>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iomanip>
#include <initializer_list>
#include <iostream>
#include <iterator>
#include <limits>
#include <locale>
#include <optional>
#include <span>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <system_error>
#include <tuple>
#include <type_traits>
#include <utility>
#include <variant>
#include <vector>

template <class T>
constexpr bool setmin(T& current, const T& value) {
    if (current > value) {
        current = value;
        return true;
    }
    return false;
}

template <class T>
constexpr bool setmax(T& current, const T& value) {
    if (current < value) {
        current = value;
        return true;
    }
    return false;
}

template <class T>
std::vector<T> mat(std::initializer_list<T> values) {
    return std::vector<T>(values);
}

template <class T>
std::vector<T> mat(const T& value, std::size_t count) {
    return std::vector<T>(count, value);
}

template <class T, class... Sizes>
    requires (sizeof...(Sizes) > 0)
auto mat(const T& value, std::size_t count, Sizes... sizes) {
    auto inner = mat(value, static_cast<std::size_t>(sizes)...);
    return std::vector<decltype(inner)>(count, inner);
}

template <class T>
constexpr int sig(const T& value) {
    return value > T{} ? 1 : (value < T{} ? -1 : 0);
}

struct P {
    double x = 0.0;
    double y = 0.0;

    constexpr P() = default;
    constexpr P(double x_value, double y_value) : x(x_value), y(y_value) {}

    constexpr bool operator==(const P&) const = default;
    constexpr std::partial_ordering operator<=>(const P&) const = default;

    constexpr P operator+(P other) const { return {x + other.x, y + other.y}; }
    constexpr P operator-(P other) const { return {x - other.x, y - other.y}; }
    constexpr P operator*(double scale) const { return {x * scale, y * scale}; }
    constexpr double dot(P other) const { return x * other.x + y * other.y; }
    constexpr double det(P other) const { return x * other.y - y * other.x; }
    constexpr double abs2() const { return dot(*this); }

    static double dist2_sp(std::pair<P, P> segment, P point) {
        const auto [p1, p2] = segment;
        if ((p2 - p1).dot(point - p1) <= 0.0) {
            return (point - p1).abs2();
        }
        if ((p1 - p2).dot(point - p2) <= 0.0) {
            return (point - p2).abs2();
        }
        return dist2_lp(segment, point);
    }

    static double dist2_lp(std::pair<P, P> line, P point) {
        const auto [p1, p2] = line;
        const double determinant = (p2 - p1).det(point - p1);
        return determinant * determinant / (p2 - p1).abs2();
    }

    static bool crs_sp(std::pair<P, P> segment, P point) {
        return crs_lp(segment, point)
            && (point - segment.first).dot(point - segment.second) <= 0.0;
    }

    static bool crs_lp(std::pair<P, P> line, P point) {
        return (line.second - line.first).det(point - line.first) == 0.0;
    }

    static bool crs_ss(std::pair<P, P> first, std::pair<P, P> second) {
        const auto [p1, p2] = first;
        const auto [q1, q2] = second;
        const auto sort_pair = [](double a, double b) {
            return a < b ? std::pair{a, b} : std::pair{b, a};
        };
        const auto [lp0, up0] = sort_pair(p1.x, p2.x);
        const auto [lq0, uq0] = sort_pair(q1.x, q2.x);
        const auto [lp1, up1] = sort_pair(p1.y, p2.y);
        const auto [lq1, uq1] = sort_pair(q1.y, q2.y);
        if (up0 < lq0 || uq0 < lp0 || up1 < lq1 || uq1 < lp1) {
            return false;
        }
        return sig((p2 - p1).det(q1 - p1)) * sig((p2 - p1).det(q2 - p1)) <= 0
            && sig((q2 - q1).det(p1 - q1)) * sig((q2 - q1).det(p2 - q1)) <= 0;
    }

    static std::optional<P> pi_ll(std::pair<P, P> first, std::pair<P, P> second) {
        const auto [p1, p2] = first;
        const auto [q1, q2] = second;
        const double determinant = (q2 - q1).det(p2 - p1);
        if (determinant == 0.0) {
            return std::nullopt;
        }
        const P result = p1 * determinant + (p2 - p1) * (q2 - q1).det(q1 - p1);
        return P(result.x / determinant, result.y / determinant);
    }
};

inline constexpr std::size_t MAX_T = 5000;

struct Input {
    double eps = 0.0;
    double delta = 0.0;
    std::pair<std::int64_t, std::int64_t> s{};
    std::vector<std::pair<std::int64_t, std::int64_t>> ps;
    std::vector<std::tuple<std::int64_t, std::int64_t, std::int64_t, std::int64_t>> walls;
    std::vector<std::pair<std::int64_t, std::int64_t>> fs;
    std::vector<double> alphas;
};

struct ParseError {
    std::string message;
};

template <class T>
class Result {
public:
    static Result success(T value) { return Result(std::move(value)); }
    static Result failure(std::string message) { return Result(ParseError{std::move(message)}); }

    bool has_value() const noexcept { return std::holds_alternative<T>(data_); }
    explicit operator bool() const noexcept { return has_value(); }

    T& value() & { return std::get<T>(data_); }
    const T& value() const & { return std::get<T>(data_); }
    T&& value() && { return std::get<T>(std::move(data_)); }
    const std::string& error() const { return std::get<ParseError>(data_).message; }

    T& operator*() { return value(); }
    const T& operator*() const { return value(); }
    T* operator->() { return &value(); }
    const T* operator->() const { return &value(); }

private:
    explicit Result(T value) : data_(std::in_place_type<T>, std::move(value)) {}
    explicit Result(ParseError error) : data_(std::in_place_type<ParseError>, std::move(error)) {}
    std::variant<T, ParseError> data_;
};

template <class T>
struct RangeBounds {
    std::optional<T> lower;
    std::optional<T> upper;
    bool include_lower = true;
    bool include_upper = false;

    constexpr bool contains(const T& value) const {
        return (!lower || (include_lower ? *lower <= value : *lower < value))
            && (!upper || (include_upper ? value <= *upper : value < *upper));
    }
};

template <class T>
constexpr RangeBounds<T> range(T lower, T upper) {
    return {lower, upper, true, false};
}

template <class T>
constexpr RangeBounds<T> range_inclusive(T lower, T upper) {
    return {lower, upper, true, true};
}

namespace converted_detail {

inline std::pair<char32_t, std::size_t> decode_utf8(std::string_view text, std::size_t offset) {
    if (offset >= text.size()) {
        return {0, 0};
    }
    const auto first = static_cast<unsigned char>(text[offset]);
    if (first < 0x80U) {
        return {first, 1};
    }
    const std::size_t length = first >= 0xC2U && first <= 0xDFU ? 2
        : (first >= 0xE0U && first <= 0xEFU ? 3
        : (first >= 0xF0U && first <= 0xF4U ? 4 : 0));
    if (length == 0 || text.size() - offset < length) {
        return {0, 0};
    }
    char32_t value = static_cast<char32_t>(first & (0x7FU >> length));
    for (std::size_t i = 1; i < length; ++i) {
        const auto byte = static_cast<unsigned char>(text[offset + i]);
        if ((byte & 0xC0U) != 0x80U) {
            return {0, 0};
        }
        value = (value << 6U) | static_cast<char32_t>(byte & 0x3FU);
    }
    if ((length == 2 && value < 0x80U) || (length == 3 && value < 0x800U)
        || (length == 4 && value < 0x10000U) || value > 0x10FFFFU
        || (value >= 0xD800U && value <= 0xDFFFU)) {
        return {0, 0};
    }
    return {value, length};
}

inline bool is_whitespace(char32_t value) {
    return (value >= U'\t' && value <= U'\r') || value == U' '
        || value == 0x85U || value == 0xA0U || value == 0x1680U
        || (value >= 0x2000U && value <= 0x200AU) || value == 0x2028U
        || value == 0x2029U || value == 0x202FU || value == 0x205FU || value == 0x3000U;
}

class Tokens {
public:
    explicit Tokens(std::string_view text) : text_(text) {}

    std::optional<std::string_view> next() {
        while (position_ < text_.size()) {
            const auto [codepoint, length] = decode_utf8(text_, position_);
            if (length == 0 || !is_whitespace(codepoint)) {
                break;
            }
            position_ += length;
        }
        if (position_ == text_.size()) {
            return std::nullopt;
        }
        const std::size_t start = position_;
        while (position_ < text_.size()) {
            const auto [codepoint, length] = decode_utf8(text_, position_);
            if (length != 0 && is_whitespace(codepoint)) {
                break;
            }
            position_ += length == 0 ? 1 : length;
        }
        return text_.substr(start, position_ - start);
    }

private:
    std::string_view text_;
    std::size_t position_ = 0;
};

inline std::string_view trim(std::string_view text) {
    std::size_t start = 0;
    while (start < text.size()) {
        const auto [codepoint, length] = decode_utf8(text, start);
        if (length == 0 || !is_whitespace(codepoint)) {
            break;
        }
        start += length;
    }
    std::size_t end = start;
    for (std::size_t position = start; position < text.size();) {
        const auto [codepoint, length] = decode_utf8(text, position);
        position += length == 0 ? 1 : length;
        if (length == 0 || !is_whitespace(codepoint)) {
            end = position;
        }
    }
    return text.substr(start, end - start);
}

inline std::string display_double(double value) {
    if (std::isnan(value)) {
        return "NaN";
    }
    std::array<char, 2048> buffer{};
    const auto result = std::to_chars(buffer.data(), buffer.data() + buffer.size(), value,
                                    std::chars_format::fixed);
    if (result.ec != std::errc{}) {
        throw std::runtime_error("Failed to format floating-point value");
    }
    return std::string(buffer.data(), result.ptr);
}

template <class T>
std::string display(const T& value) {
    if constexpr (std::is_floating_point_v<T>) {
        return display_double(static_cast<double>(value));
    } else if constexpr (std::is_same_v<T, char32_t>) {
        std::string result;
        const auto append = [&result](char32_t byte) { result.push_back(static_cast<char>(byte)); };
        if (value < 0x80U) {
            append(value);
        } else if (value < 0x800U) {
            append(0xC0U | (value >> 6U));
            append(0x80U | (value & 0x3FU));
        } else if (value < 0x10000U) {
            append(0xE0U | (value >> 12U));
            append(0x80U | ((value >> 6U) & 0x3FU));
            append(0x80U | (value & 0x3FU));
        } else {
            append(0xF0U | (value >> 18U));
            append(0x80U | ((value >> 12U) & 0x3FU));
            append(0x80U | ((value >> 6U) & 0x3FU));
            append(0x80U | (value & 0x3FU));
        }
        return result;
    } else {
        std::ostringstream stream;
        stream.imbue(std::locale::classic());
        stream << value;
        return stream.str();
    }
}

template <class T>
std::optional<T> parse_token(std::string_view token) {
    if constexpr (std::is_same_v<T, char> || std::is_same_v<T, char32_t>) {
        const auto [codepoint, length] = decode_utf8(token, 0);
        if (length == 0 || length != token.size()) {
            return std::nullopt;
        }
        if constexpr (std::is_same_v<T, char>) {
            if (codepoint > 0x7FU) {
                return std::nullopt;
            }
        }
        return static_cast<T>(codepoint);
    } else if constexpr (std::is_same_v<T, bool>) {
        if (token == "true") {
            return true;
        }
        if (token == "false") {
            return false;
        }
        return std::nullopt;
    } else if constexpr (std::is_integral_v<T> || std::is_floating_point_v<T>) {
        if (!token.empty() && token.front() == '+') {
            token.remove_prefix(1);
            if (!token.empty() && (token.front() == '+' || token.front() == '-')) {
                return std::nullopt;
            }
        }
        if (token.empty()) {
            return std::nullopt;
        }
        T value{};
        const auto result = std::from_chars(token.data(), token.data() + token.size(), value);
        if (result.ec != std::errc{} || result.ptr != token.data() + token.size()) {
            return std::nullopt;
        }
        return value;
    } else {
        std::istringstream stream{std::string(token)};
        stream.imbue(std::locale::classic());
        T value{};
        stream >> std::noskipws >> value;
        if (!stream || stream.peek() != std::char_traits<char>::eof()) {
            return std::nullopt;
        }
        return value;
    }
}

inline std::int64_t round_to_int64(double value) {
    value = std::round(value);
    if (std::isnan(value)) {
        return 0;
    }
    if (value >= static_cast<double>(std::numeric_limits<std::int64_t>::max())) {
        return std::numeric_limits<std::int64_t>::max();
    }
    if (value <= static_cast<double>(std::numeric_limits<std::int64_t>::min())) {
        return std::numeric_limits<std::int64_t>::min();
    }
    return static_cast<std::int64_t>(value);
}

inline void write_public_input(std::ostream& stream, const Input& input) {
    std::ostringstream text;
    text.imbue(std::locale::classic());
    text << input.ps.size() << ' ' << input.walls.size() << ' '
         << std::fixed << std::setprecision(2) << input.eps << ' ' << input.delta << '\n';
    text << input.s.first << ' ' << input.s.second << '\n';
    for (const auto& [x, y] : input.ps) {
        text << x << ' ' << y << '\n';
    }
    for (const auto& [x1, y1, x2, y2] : input.walls) {
        text << x1 << ' ' << y1 << ' ' << x2 << ' ' << y2 << '\n';
    }
    stream << text.str();
}

}

template <class T, class R = RangeBounds<T>>
Result<T> read(std::optional<std::string_view> token, const R& bounds) {
    if (!token) {
        return Result<T>::failure("Unexpected EOF");
    }
    const auto value = converted_detail::parse_token<T>(*token);
    if (!value) {
        return Result<T>::failure("Parse error: " + std::string(*token));
    }
    if (!bounds.contains(*value)) {
        return Result<T>::failure("Out of range: " + converted_detail::display(*value));
    }
    return Result<T>::success(*value);
}

inline std::ostream& operator<<(std::ostream& stream, const Input& input) {
    converted_detail::write_public_input(stream, input);
    for (std::size_t i = 0; i < MAX_T; ++i) {
        stream << converted_detail::display_double(input.alphas.at(i)) << '\n';
    }
    for (std::size_t i = 0; i < MAX_T; ++i) {
        stream << std::to_string(input.fs.at(i).first) << ' '
               << std::to_string(input.fs.at(i).second) << '\n';
    }
    return stream;
}

inline Input parse_input(std::string_view text) {
    converted_detail::Tokens tokens(text);
    const auto take = [&tokens]<class T>() {
        const auto token = tokens.next();
        if (!token) {
            throw std::runtime_error("Unexpected EOF");
        }
        const auto value = converted_detail::parse_token<T>(*token);
        if (!value) {
            throw std::runtime_error("Parse error: " + std::string(*token));
        }
        return *value;
    };
    const std::size_t point_count = take.template operator()<std::size_t>();
    const std::size_t wall_count = take.template operator()<std::size_t>();
    Input input;
    input.eps = take.template operator()<double>();
    input.delta = take.template operator()<double>();
    input.s.first = take.template operator()<std::int64_t>();
    input.s.second = take.template operator()<std::int64_t>();
    input.ps.resize(point_count);
    for (auto& [x, y] : input.ps) {
        x = take.template operator()<std::int64_t>();
        y = take.template operator()<std::int64_t>();
    }
    input.walls.resize(wall_count);
    for (auto& [x1, y1, x2, y2] : input.walls) {
        x1 = take.template operator()<std::int64_t>();
        y1 = take.template operator()<std::int64_t>();
        x2 = take.template operator()<std::int64_t>();
        y2 = take.template operator()<std::int64_t>();
    }
    input.alphas.resize(MAX_T);
    for (double& alpha : input.alphas) {
        alpha = take.template operator()<double>();
    }
    input.fs.resize(MAX_T);
    for (auto& [x, y] : input.fs) {
        x = take.template operator()<std::int64_t>();
        y = take.template operator()<std::int64_t>();
    }
    return input;
}

struct Output {
    std::vector<std::tuple<char, std::int64_t, std::int64_t>> out;
};

namespace converted_detail {

inline Result<std::tuple<char, std::int64_t, std::int64_t>> parse_action(std::string_view line) {
    using Action = std::tuple<char, std::int64_t, std::int64_t>;
    Tokens tokens(line);
    auto action = read<char32_t>(tokens.next(), range(U'A', U'Z'));
    if (!action) {
        return Result<Action>::failure(action.error());
    }
    auto x = read<std::int64_t>(tokens.next(), range_inclusive<std::int64_t>(-100000, 100000));
    if (!x) {
        return Result<Action>::failure(x.error());
    }
    auto y = read<std::int64_t>(tokens.next(), range_inclusive<std::int64_t>(-100000, 100000));
    if (!y) {
        return Result<Action>::failure(y.error());
    }
    const char command = static_cast<char>(*action);
    if (command != 'A' && command != 'S') {
        return Result<Action>::failure("Invalid action: " + std::string(1, command));
    }
    const std::int64_t magnitude_squared = *x * *x + *y * *y;
    if ((command == 'A' && magnitude_squared > 500 * 500)
        || (command == 'S' && magnitude_squared > INT64_C(10000000000))
        || (command == 'S' && *x == 0 && *y == 0)) {
        return Result<Action>::failure("Out of range: (" + std::to_string(*x) + ", "
                                       + std::to_string(*y) + ")");
    }
    return Result<Action>::success({command, *x, *y});
}

}

inline Result<Output> parse_output(const Input&, std::string_view text) {
    Output output;
    std::size_t start = 0;
    while (start < text.size()) {
        const std::size_t end = text.find('\n', start);
        const auto line = text.substr(start, end == std::string_view::npos ? text.size() - start : end - start);
        start = end == std::string_view::npos ? text.size() : end + 1;
        if (line.starts_with('#')) {
            continue;
        }
        auto action = converted_detail::parse_action(line);
        if (!action) {
            return Result<Output>::failure(action.error());
        }
        output.out.push_back(*action);
    }
    if (output.out.size() > MAX_T) {
        return Result<Output>::failure("Too many actions: " + std::to_string(output.out.size()));
    }
    return Result<Output>::success(std::move(output));
}

namespace converted_detail {

constexpr std::pair<std::uint64_t, std::uint64_t> wide_multiply(std::uint64_t a, std::uint64_t b) {
    constexpr std::uint64_t mask = UINT64_C(0xFFFFFFFF);
    const std::uint64_t a_low = a & mask;
    const std::uint64_t a_high = a >> 32;
    const std::uint64_t b_low = b & mask;
    const std::uint64_t b_high = b >> 32;
    const std::uint64_t low_product = a_low * b_low;
    const std::uint64_t middle = a_high * b_low + (low_product >> 32);
    const std::uint64_t middle_low = (middle & mask) + a_low * b_high;
    const std::uint64_t high = a_high * b_high + (middle >> 32) + (middle_low >> 32);
    const std::uint64_t low = (middle_low << 32) | (low_product & mask);
    return {high, low};
}

class ChaCha20Rng {
public:
    explicit ChaCha20Rng(std::uint64_t seed) {
        for (std::uint32_t& word : key_) {
            seed = seed * UINT64_C(6364136223846793005) + UINT64_C(11634580027462260723);
            const auto shifted = static_cast<std::uint32_t>(((seed >> 18) ^ seed) >> 27);
            word = std::rotr(shifted, static_cast<int>(seed >> 59));
        }
    }

    std::uint32_t next_u32() {
        if (index_ == buffer_.size()) {
            refill();
        }
        return buffer_[index_++];
    }

    std::uint64_t next_u64() {
        const std::uint64_t low = next_u32();
        const std::uint64_t high = next_u32();
        return (high << 32) | low;
    }

    double uniform_double() {
        return static_cast<double>(next_u64() >> 11) * 0x1.0p-53;
    }

    double open01() {
        return std::bit_cast<double>((next_u64() >> 12) | UINT64_C(0x3FF0000000000000))
            - (1.0 - std::numeric_limits<double>::epsilon() / 2.0);
    }

    template <std::signed_integral T>
    T gen_range_inclusive(T low, T high) {
        static_assert(sizeof(T) == 4 || sizeof(T) == 8);
        if (low > high) {
            throw std::invalid_argument("Empty random range");
        }
        using Unsigned = std::make_unsigned_t<T>;
        const Unsigned width = static_cast<Unsigned>(high) - static_cast<Unsigned>(low) + Unsigned{1};
        if (width == 0) {
            if constexpr (sizeof(T) == 4) {
                return std::bit_cast<T>(next_u32());
            } else {
                return std::bit_cast<T>(next_u64());
            }
        }
        const Unsigned zone = (width << std::countl_zero(width)) - Unsigned{1};
        for (;;) {
            Unsigned upper{};
            Unsigned lower{};
            if constexpr (sizeof(T) == 4) {
                const std::uint64_t product = static_cast<std::uint64_t>(next_u32()) * width;
                upper = static_cast<Unsigned>(product >> 32);
                lower = static_cast<Unsigned>(product);
            } else {
                const auto product = wide_multiply(next_u64(), width);
                upper = product.first;
                lower = product.second;
            }
            if (lower <= zone) {
                return std::bit_cast<T>(static_cast<Unsigned>(static_cast<Unsigned>(low) + upper));
            }
        }
    }

    double standard_normal();

private:
    static void quarter_round(std::uint32_t& a, std::uint32_t& b,
                              std::uint32_t& c, std::uint32_t& d) {
        a += b;
        d = std::rotl(d ^ a, 16);
        c += d;
        b = std::rotl(b ^ c, 12);
        a += b;
        d = std::rotl(d ^ a, 8);
        c += d;
        b = std::rotl(b ^ c, 7);
    }

    void refill() {
        std::array<std::uint32_t, 16> state{
            0x61707865U, 0x3320646EU, 0x79622D32U, 0x6B206574U,
            key_[0], key_[1], key_[2], key_[3], key_[4], key_[5], key_[6], key_[7],
            static_cast<std::uint32_t>(counter_), static_cast<std::uint32_t>(counter_ >> 32), 0, 0
        };
        auto words = state;
        for (int round = 0; round < 10; ++round) {
            quarter_round(words[0], words[4], words[8], words[12]);
            quarter_round(words[1], words[5], words[9], words[13]);
            quarter_round(words[2], words[6], words[10], words[14]);
            quarter_round(words[3], words[7], words[11], words[15]);
            quarter_round(words[0], words[5], words[10], words[15]);
            quarter_round(words[1], words[6], words[11], words[12]);
            quarter_round(words[2], words[7], words[8], words[13]);
            quarter_round(words[3], words[4], words[9], words[14]);
        }
        for (std::size_t i = 0; i < words.size(); ++i) {
            buffer_[i] = words[i] + state[i];
        }
        ++counter_;
        index_ = 0;
    }

    std::array<std::uint32_t, 8> key_{};
    std::array<std::uint32_t, 16> buffer_{};
    std::uint64_t counter_ = 0;
    std::size_t index_ = 16;
};

}

namespace converted_detail {

    inline constexpr double ZIG_NORM_R = 3.654152885361008796;
    inline constexpr std::array<double, 257> ZIG_NORM_X = {
        3.910757959537090045, 3.654152885361008796, 3.449278298560964462, 3.320244733839166074,
        3.224575052047029100, 3.147889289517149969, 3.083526132001233044, 3.027837791768635434,
        2.978603279880844834, 2.934366867207854224, 2.894121053612348060, 2.857138730872132548,
        2.822877396825325125, 2.790921174000785765, 2.760944005278822555, 2.732685359042827056,
        2.705933656121858100, 2.680514643284522158, 2.656283037575502437, 2.633116393630324570,
        2.610910518487548515, 2.589575986706995181, 2.569035452680536569, 2.549221550323460761,
        2.530075232158516929, 2.511544441625342294, 2.493583041269680667, 2.476149939669143318,
        2.459208374333311298, 2.442725318198956774, 2.426670984935725972, 2.411018413899685520,
        2.395743119780480601, 2.380822795170626005, 2.366237056715818632, 2.351967227377659952,
        2.337996148795031370, 2.324308018869623016, 2.310888250599850036, 2.297723348901329565,
        2.284800802722946056, 2.272108990226823888, 2.259637095172217780, 2.247375032945807760,
        2.235313384928327984, 2.223443340090905718, 2.211756642882544366, 2.200245546609647995,
        2.188902771624720689, 2.177721467738641614, 2.166695180352645966, 2.155817819875063268,
        2.145083634046203613, 2.134487182844320152, 2.124023315687815661, 2.113687150684933957,
        2.103474055713146829, 2.093379631137050279, 2.083399693996551783, 2.073530263516978778,
        2.063767547809956415, 2.054107931648864849, 2.044547965215732788, 2.035084353727808715,
        2.025713947862032960, 2.016433734904371722, 2.007240830558684852, 1.998132471356564244,
        1.989106007615571325, 1.980158896898598364, 1.971288697931769640, 1.962493064942461896,
        1.953769742382734043, 1.945116560006753925, 1.936531428273758904, 1.928012334050718257,
        1.919557336591228847, 1.911164563769282232, 1.902832208548446369, 1.894558525668710081,
        1.886341828534776388, 1.878180486290977669, 1.870072921069236838, 1.862017605397632281,
        1.854013059758148119, 1.846057850283119750, 1.838150586580728607, 1.830289919680666566,
        1.822474540091783224, 1.814703175964167636, 1.806974591348693426, 1.799287584547580199,
        1.791640986550010028, 1.784033659547276329, 1.776464495522344977, 1.768932414909077933,
        1.761436365316706665, 1.753975320315455111, 1.746548278279492994, 1.739154261283669012,
        1.731792314050707216, 1.724461502945775715, 1.717160915015540690, 1.709889657069006086,
        1.702646854797613907, 1.695431651932238548, 1.688243209434858727, 1.681080704722823338,
        1.673943330923760353, 1.666830296159286684, 1.659740822855789499, 1.652674147080648526,
        1.645629517902360339, 1.638606196773111146, 1.631603456932422036, 1.624620582830568427,
        1.617656869570534228, 1.610711622367333673, 1.603784156023583041, 1.596873794420261339,
        1.589979870021648534, 1.583101723393471438, 1.576238702733332886, 1.569390163412534456,
        1.562555467528439657, 1.555733983466554893, 1.548925085471535512, 1.542128153226347553,
        1.535342571438843118, 1.528567729435024614, 1.521803020758293101, 1.515047842773992404,
        1.508301596278571965, 1.501563685112706548, 1.494833515777718391, 1.488110497054654369,
        1.481394039625375747, 1.474683555695025516, 1.467978458615230908, 1.461278162507407830,
        1.454582081885523293, 1.447889631277669675, 1.441200224845798017, 1.434513276002946425,
        1.427828197027290358, 1.421144398672323117, 1.414461289772464658, 1.407778276843371534,
        1.401094763676202559, 1.394410150925071257, 1.387723835686884621, 1.381035211072741964,
        1.374343665770030531, 1.367648583594317957, 1.360949343030101844, 1.354245316759430606,
        1.347535871177359290, 1.340820365893152122, 1.334098153216083604, 1.327368577624624679,
        1.320630975217730096, 1.313884673146868964, 1.307128989027353860, 1.300363230327433728,
        1.293586693733517645, 1.286798664489786415, 1.279998415710333237, 1.273185207661843732,
        1.266358287014688333, 1.259516886060144225, 1.252660221891297887, 1.245787495544997903,
        1.238897891102027415, 1.231990574742445110, 1.225064693752808020, 1.218119375481726552,
        1.211153726239911244, 1.204166830140560140, 1.197157747875585931, 1.190125515422801650,
        1.183069142678760732, 1.175987612011489825, 1.168879876726833800, 1.161744859441574240,
        1.154581450355851802, 1.147388505416733873, 1.140164844363995789, 1.132909248648336975,
        1.125620459211294389, 1.118297174115062909, 1.110938046009249502, 1.103541679420268151,
        1.096106627847603487, 1.088631390649514197, 1.081114409698889389, 1.073554065787871714,
        1.065948674757506653, 1.058296483326006454, 1.050595664586207123, 1.042844313139370538,
        1.035040439828605274, 1.027181966030751292, 1.019266717460529215, 1.011292417434978441,
        1.003256679539591412, 0.995156999629943084, 0.986990747093846266, 0.978755155288937750,
        0.970447311058864615, 0.962064143217605250, 0.953602409875572654, 0.945058684462571130,
        0.936429340280896860, 0.927710533396234771, 0.918898183643734989, 0.909987953490768997,
        0.900975224455174528, 0.891855070726792376, 0.882622229578910122, 0.873271068082494550,
        0.863795545546826915, 0.854189171001560554, 0.844444954902423661, 0.834555354079518752,
        0.824512208745288633, 0.814306670128064347, 0.803929116982664893, 0.793369058833152785,
        0.782615023299588763, 0.771654424216739354, 0.760473406422083165, 0.749056662009581653,
        0.737387211425838629, 0.725446140901303549, 0.713212285182022732, 0.700661841097584448,
        0.687767892786257717, 0.674499822827436479, 0.660822574234205984, 0.646695714884388928,
        0.632072236375024632, 0.616896989996235545, 0.601104617743940417, 0.584616766093722262,
        0.567338257040473026, 0.549151702313026790, 0.529909720646495108, 0.509423329585933393,
        0.487443966121754335, 0.463634336771763245, 0.437518402186662658, 0.408389134588000746,
        0.375121332850465727, 0.335737519180459465, 0.286174591747260509, 0.215241895913273806,
        0.000000000000000000
    };
    inline constexpr std::array<double, 257> ZIG_NORM_F = {
        0.000477467764586655, 0.001260285930498598, 0.002609072746106363, 0.004037972593371872,
        0.005522403299264754, 0.007050875471392110, 0.008616582769422917, 0.010214971439731100,
        0.011842757857943104, 0.013497450601780807, 0.015177088307982072, 0.016880083152595839,
        0.018605121275783350, 0.020351096230109354, 0.022117062707379922, 0.023902203305873237,
        0.025705804008632656, 0.027527235669693315, 0.029365939758230111, 0.031221417192023690,
        0.033093219458688698, 0.034980941461833073, 0.036884215688691151, 0.038802707404656918,
        0.040736110656078753, 0.042684144916619378, 0.044646552251446536, 0.046623094902089664,
        0.048613553216035145, 0.050617723861121788, 0.052635418276973649, 0.054666461325077916,
        0.056710690106399467, 0.058767952921137984, 0.060838108349751806, 0.062921024437977854,
        0.065016577971470438, 0.067124653828023989, 0.069245144397250269, 0.071377949059141965,
        0.073522973714240991, 0.075680130359194964, 0.077849336702372207, 0.080030515814947509,
        0.082223595813495684, 0.084428509570654661, 0.086645194450867782, 0.088873592068594229,
        0.091113648066700734, 0.093365311913026619, 0.095628536713353335, 0.097903279039215627,
        0.100189498769172020, 0.102487158942306270, 0.104796225622867056, 0.107116667775072880,
        0.109448457147210021, 0.111791568164245583, 0.114145977828255210, 0.116511665626037014,
        0.118888613443345698, 0.121276805485235437, 0.123676228202051403, 0.126086870220650349,
        0.128508722280473636, 0.130941777174128166, 0.133386029692162844, 0.135841476571757352,
        0.138308116449064322, 0.140785949814968309, 0.143274978974047118, 0.145775208006537926,
        0.148286642733128721, 0.150809290682410169, 0.153343161060837674, 0.155888264725064563,
        0.158444614156520225, 0.161012223438117663, 0.163591108232982951, 0.166181285765110071,
        0.168782774801850333, 0.171395595638155623, 0.174019770082499359, 0.176655321444406654,
        0.179302274523530397, 0.181960655600216487, 0.184630492427504539, 0.187311814224516926,
        0.190004651671193070, 0.192709036904328807, 0.195425003514885592, 0.198152586546538112,
        0.200891822495431333, 0.203642749311121501, 0.206405406398679298, 0.209179834621935651,
        0.211966076307852941, 0.214764175252008499, 0.217574176725178370, 0.220396127481011589,
        0.223230075764789593, 0.226076071323264877, 0.228934165415577484, 0.231804410825248525,
        0.234686861873252689, 0.237581574432173676, 0.240488605941449107, 0.243408015423711988,
        0.246339863502238771, 0.249284212419516704, 0.252241126056943765, 0.255210669955677150,
        0.258192911338648023, 0.261187919133763713, 0.264195763998317568, 0.267216518344631837,
        0.270250256366959984, 0.273297054069675804, 0.276356989296781264, 0.279430141762765316,
        0.282516593084849388, 0.285616426816658109, 0.288729728483353931, 0.291856585618280984,
        0.294997087801162572, 0.298151326697901342, 0.301319396102034120, 0.304501391977896274,
        0.307697412505553769, 0.310907558127563710, 0.314131931597630143, 0.317370638031222396,
        0.320623784958230129, 0.323891482377732021, 0.327173842814958593, 0.330470981380537099,
        0.333783015832108509, 0.337110066638412809, 0.340452257045945450, 0.343809713148291340,
        0.347182563958251478, 0.350570941482881204, 0.353974980801569250, 0.357394820147290515,
        0.360830600991175754, 0.364282468130549597, 0.367750569780596226, 0.371235057669821344,
        0.374736087139491414, 0.378253817247238111, 0.381788410875031348, 0.385340034841733958,
        0.388908860020464597, 0.392495061461010764, 0.396098818517547080, 0.399720314981931668,
        0.403359739222868885, 0.407017284331247953, 0.410693148271983222, 0.414387534042706784,
        0.418100649839684591, 0.421832709231353298, 0.425583931339900579, 0.429354541031341519,
        0.433144769114574058, 0.436954852549929273, 0.440785034667769915, 0.444635565397727750,
        0.448506701509214067, 0.452398706863882505, 0.456311852680773566, 0.460246417814923481,
        0.464202689050278838, 0.468180961407822172, 0.472181538469883255, 0.476204732721683788,
        0.480250865911249714, 0.484320269428911598, 0.488413284707712059, 0.492530263646148658,
        0.496671569054796314, 0.500837575128482149, 0.505028667945828791, 0.509245245998136142,
        0.513487720749743026, 0.517756517232200619, 0.522052074674794864, 0.526374847174186700,
        0.530725304406193921, 0.535103932383019565, 0.539511234259544614, 0.543947731192649941,
        0.548413963257921133, 0.552910490428519918, 0.557437893621486324, 0.561996775817277916,
        0.566587763258951771, 0.571211506738074970, 0.575868682975210544, 0.580559996103683473,
        0.585286179266300333, 0.590047996335791969, 0.594846243770991268, 0.599681752622167719,
        0.604555390700549533, 0.609468064928895381, 0.614420723892076803, 0.619414360609039205,
        0.624450015550274240, 0.629528779928128279, 0.634651799290960050, 0.639820277456438991,
        0.645035480824251883, 0.650298743114294586, 0.655611470583224665, 0.660975147780241357,
        0.666391343912380640, 0.671861719900766374, 0.677388036222513090, 0.682972161648791376,
        0.688616083008527058, 0.694321916130032579, 0.700091918140490099, 0.705928501336797409,
        0.711834248882358467, 0.717811932634901395, 0.723864533472881599, 0.729995264565802437,
        0.736207598131266683, 0.742505296344636245, 0.748892447223726720, 0.755373506511754500,
        0.761953346841546475, 0.768637315803334831, 0.775431304986138326, 0.782341832659861902,
        0.789376143571198563, 0.796542330428254619, 0.803849483176389490, 0.811307874318219935,
        0.818929191609414797, 0.826726833952094231, 0.834716292992930375, 0.842915653118441077,
        0.851346258465123684, 0.860033621203008636, 0.869008688043793165, 0.878309655816146839,
        0.887984660763399880, 0.898095921906304051, 0.908726440060562912, 0.919991505048360247,
        0.932060075968990209, 0.945198953453078028, 0.959879091812415930, 0.977101701282731328,
        1.000000000000000000
    };

}

inline double converted_detail::ChaCha20Rng::standard_normal() {
    for (;;) {
        const std::uint64_t bits = next_u64();
        const auto index = static_cast<std::size_t>(bits & UINT64_C(0xFF));
        const double uniform = std::bit_cast<double>((bits >> 12) | UINT64_C(0x4000000000000000)) - 3.0;
        const double value = uniform * ZIG_NORM_X[index];
        if (std::abs(value) < ZIG_NORM_X[index + 1]) {
            return value;
        }
        if (index == 0) {
            double x = 1.0;
            double y = 0.0;
            while (-2.0 * y < x * x) {
                const double uniform_x = open01();
                const double uniform_y = open01();
                x = std::log(uniform_x) / ZIG_NORM_R;
                y = std::log(uniform_y);
            }
            return uniform < 0.0 ? x - ZIG_NORM_R : ZIG_NORM_R - x;
        }
        if (ZIG_NORM_F[index + 1] + (ZIG_NORM_F[index] - ZIG_NORM_F[index + 1]) * uniform_double()
            < std::exp(-value * value / 2.0)) {
            return value;
        }
    }
}

inline Input gen(std::uint64_t seed, char problem) {
    converted_detail::ChaCha20Rng rng(seed);
    Input input;
    constexpr std::size_t point_count = 10;
    std::size_t wall_count = 0;
    switch (problem) {
    case 'A':
        input.eps = static_cast<double>(rng.gen_range_inclusive<std::int32_t>(1, 100));
        input.delta = static_cast<double>(rng.gen_range_inclusive<std::int32_t>(1, 20)) * 0.01;
        break;
    case 'B':
        wall_count = 10;
        input.eps = static_cast<double>(rng.gen_range_inclusive<std::int32_t>(0, 1));
        input.delta = 0.01;
        break;
    case 'C':
        wall_count = static_cast<std::size_t>(rng.gen_range_inclusive<std::int32_t>(1, 10));
        input.eps = static_cast<double>(rng.gen_range_inclusive<std::int32_t>(1, 100));
        input.delta = static_cast<double>(rng.gen_range_inclusive<std::int32_t>(1, 20)) * 0.01;
        break;
    default:
        throw std::invalid_argument("Unknown problem: " + std::string(1, problem));
    }
    input.s.first = rng.gen_range_inclusive<std::int64_t>(-99999, 99999);
    input.s.second = rng.gen_range_inclusive<std::int64_t>(-99999, 99999);
    const auto too_close = [](const auto& first, const auto& second) {
        const std::int64_t dx = first.first - second.first;
        const std::int64_t dy = first.second - second.second;
        return dx * dx + dy * dy < 5000 * 5000;
    };
    input.ps.reserve(point_count);
    while (input.ps.size() < point_count) {
        const std::int64_t x = rng.gen_range_inclusive<std::int64_t>(-100000, 100000);
        const std::int64_t y = rng.gen_range_inclusive<std::int64_t>(-100000, 100000);
        const std::pair point{x, y};
        if (std::any_of(input.ps.begin(), input.ps.end(), [&](const auto& other) {
                return too_close(point, other);
            }) || too_close(point, input.s)) {
            continue;
        }
        input.ps.push_back(point);
    }
    input.walls.reserve(wall_count);
    while (input.walls.size() < wall_count) {
        const std::int64_t x1 = rng.gen_range_inclusive<std::int64_t>(-90000, 90000);
        const std::int64_t y1 = rng.gen_range_inclusive<std::int64_t>(-90000, 90000);
        std::int64_t x2 = x1 + rng.gen_range_inclusive<std::int64_t>(-100000, 100000);
        std::int64_t y2 = y1 + rng.gen_range_inclusive<std::int64_t>(-100000, 100000);
        if (((x2 < -100000 || x2 > 100000) && (y2 < -100000 || y2 > 100000))
            || (x2 == 0 && y2 == 0)) {
            continue;
        }
        x2 = std::clamp<std::int64_t>(x2, -100000, 100000);
        y2 = std::clamp<std::int64_t>(y2, -100000, 100000);
        const std::pair segment{P(static_cast<double>(x1), static_cast<double>(y1)),
                                P(static_cast<double>(x2), static_cast<double>(y2))};
        const bool intersects = std::any_of(input.walls.begin(), input.walls.end(), [&](const auto& wall) {
            const auto [wx1, wy1, wx2, wy2] = wall;
            return P::crs_ss(segment, {P(static_cast<double>(wx1), static_cast<double>(wy1)),
                                      P(static_cast<double>(wx2), static_cast<double>(wy2))});
        });
        if (!intersects && !P::crs_sp(segment, P(static_cast<double>(input.s.first),
                                                static_cast<double>(input.s.second)))) {
            input.walls.emplace_back(x1, y1, x2, y2);
        }
    }
    input.alphas.reserve(MAX_T);
    for (std::size_t i = 0; i < MAX_T; ++i) {
        for (;;) {
            const double alpha = 1.0 + rng.standard_normal() * input.delta;
            if (alpha > 0.0) {
                input.alphas.push_back(alpha);
                break;
            }
        }
    }
    input.fs.reserve(MAX_T);
    for (std::size_t i = 0; i < MAX_T; ++i) {
        const std::int64_t x = converted_detail::round_to_int64(rng.standard_normal() * input.eps);
        const std::int64_t y = converted_detail::round_to_int64(rng.standard_normal() * input.eps);
        input.fs.emplace_back(x, y);
    }
    return input;
}

struct Sim {
    std::vector<bool> visited;
    std::int64_t score = 0;
    std::int64_t crt_score = 0;
    P p;
    P v;
    std::size_t t = 0;

    explicit Sim(const Input& input)
        : visited(input.ps.size(), false),
          p(static_cast<double>(input.s.first), static_cast<double>(input.s.second)) {}

    std::tuple<int, std::vector<std::size_t>, std::int64_t>
    query(const Input& input, char move, std::int64_t x, std::int64_t y) {
        std::int64_t distance_result = -1;
        switch (move) {
        case 'A':
            v = v + P(static_cast<double>(x), static_cast<double>(y));
            break;
        case 'S': {
            double distance = 1e9;
            const P direction(static_cast<double>(x), static_cast<double>(y));
            const auto check_wall = [&](const auto& wall) {
                const auto [x1, y1, x2, y2] = wall;
                const P w1(static_cast<double>(x1), static_cast<double>(y1));
                const P w2(static_cast<double>(x2), static_cast<double>(y2));
                const auto intersection = P::pi_ll({p, p + direction}, {w1, w2});
                if (intersection && sig(direction.det(w1 - p)) * sig(direction.det(w2 - p)) <= 0
                    && (*intersection - p).dot(direction) >= 0.0) {
                    setmin(distance, std::sqrt((*intersection - p).abs2()));
                }
            };
            for (const auto& wall : input.walls) {
                check_wall(wall);
            }
            constexpr std::array<std::tuple<std::int64_t, std::int64_t, std::int64_t, std::int64_t>, 4>
                boundary{{{-100000, -100000, -100000, 100000},
                          {-100000, 100000, 100000, 100000},
                          {100000, 100000, 100000, -100000},
                          {100000, -100000, -100000, -100000}}};
            for (const auto& wall : boundary) {
                check_wall(wall);
            }
            distance *= input.alphas.at(t);
            distance_result = converted_detail::round_to_int64(distance);
            break;
        }
        default:
            throw std::logic_error("Invalid action");
        }
        v = v + P(static_cast<double>(input.fs.at(t).first), static_cast<double>(input.fs.at(t).second));
        crt_score -= 2;
        ++t;
        const P next = p + v;
        const bool collision = next.x < -100000.0 || next.x > 100000.0
            || next.y < -100000.0 || next.y > 100000.0
            || std::any_of(input.walls.begin(), input.walls.end(), [&](const auto& wall) {
                const auto [x1, y1, x2, y2] = wall;
                return P::crs_ss({P(static_cast<double>(x1), static_cast<double>(y1)),
                                  P(static_cast<double>(x2), static_cast<double>(y2))}, {p, next});
            });
        if (collision) {
            crt_score -= 100;
            v = P();
            return {1, {}, distance_result};
        }
        std::vector<std::size_t> hit;
        for (std::size_t i = 0; i < input.ps.size(); ++i) {
            if (!visited[i] && P::dist2_sp({p, next}, P(static_cast<double>(input.ps[i].first),
                                                      static_cast<double>(input.ps[i].second))) <= 1000000.0) {
                visited[i] = true;
                crt_score += 1000;
                hit.push_back(i);
            }
        }
        p = next;
        setmax(score, crt_score);
        return {0, std::move(hit), distance_result};
    }
};

namespace ahcvis_observer_detail {
struct Noop { template<class... T> void operator()(const T&...) const noexcept {} };
}

template<class Observer>
inline std::tuple<std::int64_t, std::string, std::tuple<P, P, std::vector<bool>>>
compute_score_details_observed(const Input& input, std::span<const std::tuple<char, std::int64_t, std::int64_t>> output, Observer&& observe) {
    Sim sim(input);
    observe(std::as_const(sim));
    for (const auto& [move, x, y] : output) {
        sim.query(input, move, x, y);
        observe(std::as_const(sim));
    }
    return {sim.score, std::string(), {sim.p, sim.v, std::move(sim.visited)}};
}

inline std::tuple<std::int64_t, std::string, std::tuple<P, P, std::vector<bool>>>
compute_score_details(const Input& input, std::span<const std::tuple<char, std::int64_t, std::int64_t>> output) {
    return compute_score_details_observed(input, output, ahcvis_observer_detail::Noop{});
}

template<class Observer>
inline std::pair<std::int64_t, std::string> compute_score_observed(const Input& input, const Output& output, Observer&& observe) {
    auto [score, error, details] = compute_score_details_observed(input, output.out, std::forward<Observer>(observe));
    const auto& visited = std::get<2>(details);
    if (std::any_of(visited.begin(), visited.end(), [](bool value) { return !value; })) {
        error = "Unexpected EOF";
    }
    if (!error.empty()) {
        score = 0;
    }
    return {score, std::move(error)};
}
inline std::pair<std::int64_t, std::string> compute_score(const Input& input, const Output& output) {
    return compute_score_observed(input, output, ahcvis_observer_detail::Noop{});
}

inline Result<std::string> read_line(std::istream& output, bool local, std::ostream& log = std::cout) {
    for (;;) {
        std::string line;
        bool ended_with_newline = false;
        try {
            if (!std::getline(output, line)) {
                return Result<std::string>::failure("Your program has terminated unexpectedly");
            }
            ended_with_newline = !output.eof();
        } catch (const std::ios_base::failure&) {
            return Result<std::string>::failure("Your program has terminated unexpectedly");
        }
        if (local) {
            log << line;
            if (ended_with_newline) {
                log << '\n';
            }
        }
        const std::string_view value = converted_detail::trim(line);
        if (value.empty() || value.starts_with('#')) {
            continue;
        }
        return Result<std::string>::success(std::string(value));
    }
}

struct Child {
    std::ostream& stdin_stream;
    std::istream& stdout_stream;
    std::function<void()> wait;
};

inline Result<std::int64_t> exec(Child& child, bool local, std::istream& input_stream = std::cin,
                                 std::ostream& log = std::cout) {
    const std::string text{std::istreambuf_iterator<char>(input_stream), std::istreambuf_iterator<char>()};
    if (input_stream.bad()) {
        throw std::runtime_error("Failed to read input");
    }
    const Input input = parse_input(text);
    converted_detail::write_public_input(child.stdin_stream, input);
    child.stdin_stream.flush();
    Sim sim(input);
    for (std::size_t turn = 0; turn < MAX_T; ++turn) {
        if (local) {
            std::ostringstream state;
            state.imbue(std::locale::classic());
            state << std::fixed << std::setprecision(0)
                  << "#p " << sim.p.x << ' ' << sim.p.y << '\n'
                  << "#v " << sim.v.x << ' ' << sim.v.y << '\n';
            log << state.str();
        }
        auto line = read_line(child.stdout_stream, local, log);
        if (!line) {
            return Result<std::int64_t>::failure(line.error());
        }
        auto action = converted_detail::parse_action(*line);
        if (!action) {
            return Result<std::int64_t>::failure(action.error());
        }
        const auto [move, x, y] = *action;
        const auto [result, hit, distance] = sim.query(input, move, x, y);
        if (distance >= 0) {
            child.stdin_stream << std::to_string(distance) << '\n';
        }
        child.stdin_stream << std::to_string(result) << ' ' << std::to_string(hit.size()) << '\n';
        if (!hit.empty()) {
            for (std::size_t i = 0; i < hit.size(); ++i) {
                if (i != 0) {
                    child.stdin_stream << ' ';
                }
                child.stdin_stream << std::to_string(hit[i]);
            }
            child.stdin_stream << '\n';
        }
        child.stdin_stream.flush();
        if (std::all_of(sim.visited.begin(), sim.visited.end(), [](bool value) { return value; })) {
            break;
        }
    }
    if (child.wait) {
        child.wait();
    }
    return Result<std::int64_t>::success(sim.score);
}

inline Result<std::int64_t> exec(std::ostream& child_input, std::istream& child_output, bool local,
                                 std::istream& input_stream = std::cin, std::ostream& log = std::cout,
                                 std::function<void()> wait = {}) {
    Child child{child_input, child_output, std::move(wait)};
    return exec(child, local, input_stream, log);
}
