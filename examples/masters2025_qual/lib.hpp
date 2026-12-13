#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <cstddef>
#include <cstdint>
#include <initializer_list>
#include <limits>
#include <locale>
#include <numbers>
#include <optional>
#include <ostream>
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
bool setmin(T& current, const T& candidate) {
    if (current > candidate) {
        current = candidate;
        return true;
    }
    return false;
}

template <class T>
bool setmax(T& current, const T& candidate) {
    if (current < candidate) {
        current = candidate;
        return true;
    }
    return false;
}

template <class T>
std::vector<T> mat(std::initializer_list<T> values) {
    return std::vector<T>(values);
}

template <class T>
std::vector<T> mat(const T& value, std::size_t size) {
    return std::vector<T>(size, value);
}

template <class T, class... Dimensions>
auto mat(const T& value, std::size_t size, std::size_t next,
         Dimensions... dimensions) {
    auto inner = mat(value, next, static_cast<std::size_t>(dimensions)...);
    return std::vector<decltype(inner)>(size, inner);
}

template <class T>
class Result {
    struct Error {
        std::string message;
    };

    std::variant<T, Error> storage_;

    explicit Result(T value) : storage_(std::in_place_index<0>, std::move(value)) {}
    explicit Result(Error error) : storage_(std::in_place_index<1>, std::move(error)) {}

public:
    static Result ok(T value) { return Result(std::move(value)); }
    static Result err(std::string message) { return Result(Error{std::move(message)}); }

    bool is_ok() const noexcept { return storage_.index() == 0; }
    bool is_err() const noexcept { return !is_ok(); }
    explicit operator bool() const noexcept { return is_ok(); }

    T& unwrap() {
        if (is_err()) {
            throw std::runtime_error(std::get<1>(storage_).message);
        }
        return std::get<0>(storage_);
    }

    const T& unwrap() const {
        if (is_err()) {
            throw std::runtime_error(std::get<1>(storage_).message);
        }
        return std::get<0>(storage_);
    }

    const std::string& unwrap_err() const {
        return std::get<1>(storage_).message;
    }
};

template <class T>
struct RangeBounds {
    std::optional<T> lower;
    std::optional<T> upper;
    bool lower_inclusive = true;
    bool upper_inclusive = false;

    bool contains(const T& value) const {
        return (!lower || (lower_inclusive ? *lower <= value : *lower < value)) &&
               (!upper || (upper_inclusive ? value <= *upper : value < *upper));
    }

    static RangeBounds inclusive(T low, T high) {
        return {std::move(low), std::move(high), true, true};
    }
};

namespace ore_rolling_detail {

inline char32_t decode_utf8(std::string_view text, std::size_t& offset) {
    const auto first = static_cast<unsigned char>(text.at(offset++));
    if (first < 0x80U) {
        return static_cast<char32_t>(first);
    }
    unsigned int length = 0;
    char32_t value = 0;
    char32_t minimum = 0;
    if (first >= 0xC2U && first <= 0xDFU) {
        length = 1;
        value = static_cast<char32_t>(first & 0x1FU);
        minimum = 0x80;
    } else if (first >= 0xE0U && first <= 0xEFU) {
        length = 2;
        value = static_cast<char32_t>(first & 0x0FU);
        minimum = 0x800;
    } else if (first >= 0xF0U && first <= 0xF4U) {
        length = 3;
        value = static_cast<char32_t>(first & 0x07U);
        minimum = 0x10000;
    } else {
        throw std::invalid_argument("Invalid UTF-8");
    }
    for (unsigned int index = 0; index < length; ++index) {
        if (offset >= text.size()) {
            throw std::invalid_argument("Invalid UTF-8");
        }
        const auto byte = static_cast<unsigned char>(text[offset++]);
        if ((byte & 0xC0U) != 0x80U) {
            throw std::invalid_argument("Invalid UTF-8");
        }
        value = (value << 6U) | static_cast<char32_t>(byte & 0x3FU);
    }
    if (value < minimum || value > 0x10FFFF ||
        (value >= 0xD800 && value <= 0xDFFF)) {
        throw std::invalid_argument("Invalid UTF-8");
    }
    return value;
}

inline std::string encode_utf8(char32_t value) {
    std::string result;
    if (value <= 0x7F) {
        result.push_back(static_cast<char>(value));
    } else if (value <= 0x7FF) {
        result.push_back(static_cast<char>(0xC0U | (value >> 6U)));
        result.push_back(static_cast<char>(0x80U | (value & 0x3FU)));
    } else if (value <= 0xFFFF) {
        result.push_back(static_cast<char>(0xE0U | (value >> 12U)));
        result.push_back(static_cast<char>(0x80U | ((value >> 6U) & 0x3FU)));
        result.push_back(static_cast<char>(0x80U | (value & 0x3FU)));
    } else {
        result.push_back(static_cast<char>(0xF0U | (value >> 18U)));
        result.push_back(static_cast<char>(0x80U | ((value >> 12U) & 0x3FU)));
        result.push_back(static_cast<char>(0x80U | ((value >> 6U) & 0x3FU)));
        result.push_back(static_cast<char>(0x80U | (value & 0x3FU)));
    }
    return result;
}

inline bool is_whitespace(char32_t value) {
    return (value >= 0x09 && value <= 0x0D) || value == 0x20 || value == 0x85 ||
           value == 0xA0 || value == 0x1680 || (value >= 0x2000 && value <= 0x200A) ||
           value == 0x2028 || value == 0x2029 || value == 0x202F ||
           value == 0x205F || value == 0x3000;
}

class Tokens {
    std::string_view text_;
    std::size_t offset_ = 0;

public:
    explicit Tokens(std::string_view text) : text_(text) {}

    std::optional<std::string_view> next() {
        while (offset_ < text_.size()) {
            const std::size_t begin = offset_;
            if (is_whitespace(decode_utf8(text_, offset_))) {
                continue;
            }
            while (offset_ < text_.size()) {
                const std::size_t end = offset_;
                if (is_whitespace(decode_utf8(text_, offset_))) {
                    return text_.substr(begin, end - begin);
                }
            }
            return text_.substr(begin);
        }
        return std::nullopt;
    }
};

template <class T>
bool parse_token(std::string_view text, T& value) {
    if (text.empty()) {
        return false;
    }
    if constexpr (std::is_same_v<T, char32_t>) {
        std::size_t offset = 0;
        value = decode_utf8(text, offset);
        return offset == text.size();
    } else if constexpr (std::is_same_v<T, char>) {
        if (text.size() != 1) {
            return false;
        }
        value = text.front();
        return true;
    } else if constexpr (std::is_same_v<T, bool>) {
        if (text != "true" && text != "false") {
            return false;
        }
        value = text == "true";
        return true;
    } else if constexpr (std::is_integral_v<T>) {
        if (text.front() == '+') {
            text.remove_prefix(1);
            if (text.empty() || text.front() == '-' || text.front() == '+') {
                return false;
            }
        }
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value);
        return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
    } else if constexpr (std::is_floating_point_v<T>) {
        if (text.front() == '+') {
            text.remove_prefix(1);
            if (text.empty() || text.front() == '-' || text.front() == '+') {
                return false;
            }
        }
        const auto parsed = std::from_chars(text.data(), text.data() + text.size(), value,
                                            std::chars_format::general);
        return parsed.ec == std::errc{} && parsed.ptr == text.data() + text.size();
    } else if constexpr (std::is_same_v<T, std::string>) {
        value = std::string(text);
        return true;
    } else {
        std::istringstream stream{std::string(text)};
        stream.imbue(std::locale::classic());
        stream >> std::noskipws >> value;
        return !stream.fail() && stream.peek() == std::char_traits<char>::eof();
    }
}

template <class T>
std::string display(const T& value) {
    if constexpr (std::is_same_v<T, char32_t>) {
        return encode_utf8(value);
    } else {
        std::ostringstream stream;
        stream.imbue(std::locale::classic());
        stream << std::boolalpha;
        if constexpr (std::is_same_v<T, signed char> || std::is_same_v<T, unsigned char>) {
            stream << static_cast<int>(value);
        } else {
            stream << value;
        }
        return stream.str();
    }
}

class ChaCha20Rng {
    std::array<std::uint32_t, 8> key_{};
    std::array<std::uint32_t, 16> buffer_{};
    std::uint64_t counter_ = 0;
    std::size_t index_ = 16;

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
            static_cast<std::uint32_t>(counter_),
            static_cast<std::uint32_t>(counter_ >> 32U), 0, 0};
        buffer_ = state;
        for (int round = 0; round < 10; ++round) {
            quarter_round(buffer_[0], buffer_[4], buffer_[8], buffer_[12]);
            quarter_round(buffer_[1], buffer_[5], buffer_[9], buffer_[13]);
            quarter_round(buffer_[2], buffer_[6], buffer_[10], buffer_[14]);
            quarter_round(buffer_[3], buffer_[7], buffer_[11], buffer_[15]);
            quarter_round(buffer_[0], buffer_[5], buffer_[10], buffer_[15]);
            quarter_round(buffer_[1], buffer_[6], buffer_[11], buffer_[12]);
            quarter_round(buffer_[2], buffer_[7], buffer_[8], buffer_[13]);
            quarter_round(buffer_[3], buffer_[4], buffer_[9], buffer_[14]);
        }
        for (std::size_t index = 0; index < state.size(); ++index) {
            buffer_[index] += state[index];
        }
        ++counter_;
        index_ = 0;
    }

public:
    explicit ChaCha20Rng(std::uint64_t seed) {
        for (auto& word : key_) {
            seed = seed * UINT64_C(6364136223846793005) + UINT64_C(11634580027462260723);
            const auto shifted = static_cast<std::uint32_t>(((seed >> 18U) ^ seed) >> 27U);
            word = std::rotr(shifted, static_cast<int>(seed >> 59U));
        }
    }

    std::uint32_t next_u32() {
        if (index_ == buffer_.size()) {
            refill();
        }
        return buffer_[index_++];
    }
};

class XorShiftRng {
    std::uint32_t x_ = 1;
    std::uint32_t y_;
    std::uint32_t z_;
    std::uint32_t w_;

public:
    explicit XorShiftRng(std::uint32_t seed) : y_(seed), z_(seed), w_(seed) {}

    std::uint32_t next_u32() {
        const std::uint32_t temporary = x_ ^ (x_ << 11U);
        x_ = y_;
        y_ = z_;
        z_ = w_;
        w_ = w_ ^ (w_ >> 19U) ^ temporary ^ (temporary >> 8U);
        return w_;
    }
};

template <class Rng>
std::size_t random_index(Rng& rng, std::uint32_t bound) {
    if (bound == 0) {
        throw std::invalid_argument("Empty random range");
    }
    const std::uint32_t zone = (bound << std::countl_zero(bound)) - std::uint32_t{1};
    for (;;) {
        const std::uint64_t product = static_cast<std::uint64_t>(rng.next_u32()) * bound;
        if (static_cast<std::uint32_t>(product) <= zone) {
            return static_cast<std::size_t>(product >> 32U);
        }
    }
}

template <class Container, class Rng>
void shuffle(Container& values, Rng& rng) {
    if (values.size() > (std::numeric_limits<std::uint32_t>::max)()) {
        throw std::length_error("Shuffle range too large");
    }
    for (std::size_t remaining = values.size(); remaining > 1; --remaining) {
        const std::size_t index = random_index(rng, static_cast<std::uint32_t>(remaining));
        std::swap(values[remaining - 1], values[index]);
    }
}

class Perlin {
    std::array<std::uint8_t, 256> permutation_{};

    static double multiply(double left, double right) {
        volatile double result = left * right;
        return result;
    }

    std::uint8_t hash(std::size_t x, std::size_t y) const {
        return permutation_[static_cast<std::size_t>(permutation_[x & 255U]) ^ (y & 255U)];
    }

    static double quintic(double value) {
        value = std::clamp(value, 0.0, 1.0);
        return value * value * value *
               (multiply(value, multiply(value, 6.0) - 15.0) + 10.0);
    }

    static double linear(double a, double b, double weight) {
        return multiply(b, weight) + multiply(a, 1.0 - weight);
    }

public:
    explicit Perlin(std::uint32_t seed) {
        for (std::size_t index = 0; index < permutation_.size(); ++index) {
            permutation_[index] = static_cast<std::uint8_t>(index);
        }
        XorShiftRng rng(seed);
        shuffle(permutation_, rng);
    }

    double get(const std::array<double, 2>& point) const {
        const auto corner_x = static_cast<std::ptrdiff_t>(std::floor(point[0]));
        const auto corner_y = static_cast<std::ptrdiff_t>(std::floor(point[1]));
        const double distance_x = point[0] - static_cast<double>(corner_x);
        const double distance_y = point[1] - static_cast<double>(corner_y);
        const auto gradient = [&](std::ptrdiff_t offset_x, std::ptrdiff_t offset_y) {
            const double x = distance_x - static_cast<double>(offset_x);
            const double y = distance_y - static_cast<double>(offset_y);
            switch (hash(static_cast<std::size_t>(corner_x + offset_x),
                         static_cast<std::size_t>(corner_y + offset_y)) & 3U) {
                case 0: return x + y;
                case 1: return -x + y;
                case 2: return x - y;
                default: return -x - y;
            }
        };
        const double g00 = gradient(0, 0);
        const double g10 = gradient(1, 0);
        const double g01 = gradient(0, 1);
        const double g11 = gradient(1, 1);
        const double curve_x = quintic(distance_x);
        const double curve_y = quintic(distance_y);
        const double result = linear(linear(g00, g01, curve_y),
                                     linear(g10, g11, curve_y), curve_x) *
                              (2.0 / std::numbers::sqrt2);
        return std::clamp(result, -1.0, 1.0);
    }
};

inline bool is_ore(char32_t value) { return value >= U'a' && value <= U'z'; }
inline bool is_hole(char32_t value) { return value >= U'A' && value <= U'Z'; }
inline bool is_item(char32_t value) { return value == U'@' || is_ore(value); }

inline std::int64_t rounded_score(double value) {
    value = std::round(value);
    if (std::isnan(value)) {
        return 0;
    }
    if (value >= 0x1p63) {
        return (std::numeric_limits<std::int64_t>::max)();
    }
    if (value <= -0x1p63) {
        return (std::numeric_limits<std::int64_t>::min)();
    }
    return static_cast<std::int64_t>(value);
}

}

template <class T, class R>
Result<T> read(std::optional<std::string_view> token, const R& range) {
    if (!token) {
        return Result<T>::err("Unexpected EOF");
    }
    T value{};
    if (!ore_rolling_detail::parse_token(*token, value)) {
        return Result<T>::err("Parse error: " + std::string(*token));
    }
    if (!range.contains(value)) {
        return Result<T>::err("Out of range: " + ore_rolling_detail::display(value));
    }
    return Result<T>::ok(std::move(value));
}

struct Input {
    std::size_t N = 0;
    std::size_t M = 0;
    std::vector<std::vector<char32_t>> cs;
};

inline std::ostream& operator<<(std::ostream& stream, const Input& input) {
    stream << input.N << ' ' << input.M << '\n';
    for (std::size_t row = 0; row < input.N; ++row) {
        for (const char32_t value : input.cs.at(row)) {
            stream << ore_rolling_detail::encode_utf8(value);
        }
        stream << '\n';
    }
    return stream;
}

inline Input parse_input(std::string_view text) {
    ore_rolling_detail::Tokens tokens(text);
    Input input;
    input.N = read<std::size_t>(tokens.next(), RangeBounds<std::size_t>{}).unwrap();
    input.M = read<std::size_t>(tokens.next(), RangeBounds<std::size_t>{}).unwrap();
    input.cs.reserve(input.N);
    for (std::size_t row = 0; row < input.N; ++row) {
        const auto token = tokens.next();
        if (!token) {
            throw std::runtime_error("Unexpected EOF");
        }
        std::vector<char32_t> characters;
        for (std::size_t offset = 0; offset < token->size();) {
            characters.push_back(ore_rolling_detail::decode_utf8(*token, offset));
        }
        input.cs.push_back(std::move(characters));
    }
    return input;
}

struct Action {
    enum class Type { Move, Carry, Roll };

    Type type;
    std::size_t direction;

    static Action Move(std::size_t direction) { return {Type::Move, direction}; }
    static Action Carry(std::size_t direction) { return {Type::Carry, direction}; }
    static Action Roll(std::size_t direction) { return {Type::Roll, direction}; }
};

inline constexpr std::array<std::pair<std::size_t, std::size_t>, 4> DIJ{{
    {~std::size_t{0}, 0}, {1, 0}, {0, ~std::size_t{0}}, {0, 1}}};
inline constexpr std::array<char32_t, 4> DIR{U'U', U'D', U'L', U'R'};

struct Output {
    std::vector<Action> out;
};

inline Result<Output> parse_output(const Input&, std::string_view text) {
    Output output;
    ore_rolling_detail::Tokens tokens(text);
    while (const auto token = tokens.next()) {
        const auto action = read<int>(token, RangeBounds<int>::inclusive(1, 3));
        if (action.is_err()) {
            return Result<Output>::err(action.unwrap_err());
        }
        const auto direction = read<char32_t>(tokens.next(),
                                              RangeBounds<char32_t>::inclusive(U'A', U'Z'));
        if (direction.is_err()) {
            return Result<Output>::err(direction.unwrap_err());
        }
        const auto iterator = std::find(DIR.begin(), DIR.end(), direction.unwrap());
        if (iterator == DIR.end()) {
            return Result<Output>::err("Invalid direction: " +
                                       ore_rolling_detail::encode_utf8(direction.unwrap()));
        }
        const auto index = static_cast<std::size_t>(iterator - DIR.begin());
        switch (action.unwrap()) {
            case 1: output.out.push_back(Action::Move(index)); break;
            case 2: output.out.push_back(Action::Carry(index)); break;
            case 3: output.out.push_back(Action::Roll(index)); break;
            default: throw std::logic_error("Unreachable action");
        }
    }
    if (output.out.size() > 10000) {
        return Result<Output>::err("Too many actions");
    }
    return Result<Output>::ok(std::move(output));
}

inline Input gen(std::uint64_t seed, std::string_view problem) {
    ore_rolling_detail::ChaCha20Rng rng(seed);
    constexpr std::size_t N = 20;
    const auto positions = [] {
        std::vector<std::pair<std::size_t, std::size_t>> result;
        result.reserve(N * N);
        for (std::size_t row = 0; row < N; ++row) {
            for (std::size_t column = 0; column < N; ++column) {
                result.emplace_back(row, column);
            }
        }
        return result;
    };
    if (problem == "A") {
        auto cs = mat(U'.', N, N);
        auto ps = positions();
        ore_rolling_detail::shuffle(ps, rng);
        const auto place = [&](char32_t value) {
            const auto [row, column] = ps.back();
            ps.pop_back();
            cs[row][column] = value;
        };
        place(U'A');
        for (std::size_t count = 0; count < 2 * N; ++count) {
            place(U'a');
        }
        for (std::size_t count = 0; count < 2 * N; ++count) {
            place(U'@');
        }
        return {N, 1, std::move(cs)};
    }
    if (problem == "B") {
        for (;;) {
            auto cs = mat(U'.', N, N);
            auto ps = positions();
            ore_rolling_detail::shuffle(ps, rng);
            std::array<std::pair<std::size_t, std::size_t>, 3> starts{};
            for (std::size_t kind = 0; kind < starts.size(); ++kind) {
                starts[kind] = ps.back();
                ps.pop_back();
                const auto [row, column] = starts[kind];
                cs[row][column] = U'A' + static_cast<char32_t>(kind);
            }
            for (std::size_t kind = 0; kind < starts.size(); ++kind) {
                for (std::size_t count = 0; count < N; ++count) {
                    const auto [row, column] = ps.back();
                    ps.pop_back();
                    cs[row][column] = U'a' + static_cast<char32_t>(kind);
                }
            }
            bool ok = true;
            for (std::size_t kind = 0; kind < starts.size(); ++kind) {
                const char32_t target = U'a' + static_cast<char32_t>(kind);
                const auto start = starts[kind];
                auto visited = mat(false, N, N);
                std::vector<std::pair<std::size_t, std::size_t>> stack{start};
                visited[start.first][start.second] = true;
                while (!stack.empty()) {
                    const auto [row, column] = stack.back();
                    stack.pop_back();
                    for (const auto& [delta_row, delta_column] : DIJ) {
                        const std::size_t next_row = row + delta_row;
                        const std::size_t next_column = column + delta_column;
                        if (next_row < N && next_column < N && !visited[next_row][next_column] &&
                            (cs[next_row][next_column] == U'.' ||
                             cs[next_row][next_column] == target)) {
                            visited[next_row][next_column] = true;
                            stack.emplace_back(next_row, next_column);
                        }
                    }
                }
                for (std::size_t row = 0; row < N; ++row) {
                    for (std::size_t column = 0; column < N; ++column) {
                        if (cs[row][column] == target && !visited[row][column]) {
                            ok = false;
                        }
                    }
                }
            }
            if (ok) {
                return {N, 3, std::move(cs)};
            }
        }
    }
    if (problem == "C") {
        const ore_rolling_detail::Perlin perlin(rng.next_u32());
        constexpr double D = 10.0;
        std::vector<std::tuple<double, std::size_t, std::size_t>> ps;
        ps.reserve(N * N);
        for (std::size_t row = 0; row < N; ++row) {
            for (std::size_t column = 0; column < N; ++column) {
                const double x = static_cast<double>(row) / D;
                const double y = static_cast<double>(column) / D;
                ps.emplace_back(perlin.get({x, y}), row, column);
            }
        }
        std::stable_sort(ps.begin(), ps.end(), [](const auto& left, const auto& right) {
            return std::get<0>(left) < std::get<0>(right);
        });
        auto cs = mat(U'.', N, N);
        const auto place = [&](char32_t value) {
            const std::size_t row = std::get<1>(ps.back());
            const std::size_t column = std::get<2>(ps.back());
            ps.pop_back();
            cs[row][column] = value;
        };
        for (std::size_t count = 0; count < N * N / 2; ++count) {
            place(U'@');
        }
        ore_rolling_detail::shuffle(ps, rng);
        place(U'A');
        for (std::size_t count = 0; count < 2 * N; ++count) {
            place(U'a');
        }
        return {N, 1, std::move(cs)};
    }
    throw std::invalid_argument("Unknown problem: " + std::string(problem));
}

namespace ahcvis_observer_detail {
struct Noop { template<class... T> void operator()(const T&...) const noexcept {} };
}

template<class Observer>
inline std::tuple<std::int64_t, std::string, std::monostate>
compute_score_details_observed(const Input& input, std::span<const Action> out, Observer&& observe) {
    auto cs = input.cs;
    std::pair<std::size_t, std::size_t> position{0, 0};
    std::size_t K = 0;
    std::size_t A = 0;
    for (std::size_t row = 0; row < input.N; ++row) {
        for (std::size_t column = 0; column < input.N; ++column) {
            const char32_t value = cs.at(row).at(column);
            if (value == U'A') {
                position = {row, column};
            } else if (ore_rolling_detail::is_ore(value)) {
                ++K;
            }
        }
    }
    observe(std::as_const(cs), std::as_const(position), K, A);
    for (std::size_t turn = 0; turn < out.size(); ++turn) {
        const auto [delta_row, delta_column] = DIJ.at(out[turn].direction);
        const auto error = [turn](std::string message)
            -> std::tuple<std::int64_t, std::string, std::monostate> {
            return {0, std::move(message) + " (turn " + std::to_string(turn) + ")", {}};
        };
        switch (out[turn].type) {
            case Action::Type::Move:
                position.first += delta_row;
                position.second += delta_column;
                if (position.first >= input.N || position.second >= input.N) {
                    return error("Out of the board");
                }
                break;
            case Action::Type::Carry: {
                char32_t& current = cs.at(position.first).at(position.second);
                if (!ore_rolling_detail::is_item(current)) {
                    return error("No item to carry");
                }
                const char32_t item = current;
                current = U'.';
                position.first += delta_row;
                position.second += delta_column;
                if (position.first >= input.N || position.second >= input.N) {
                    return error("Out of the board");
                }
                char32_t& destination = cs.at(position.first).at(position.second);
                if (ore_rolling_detail::is_item(destination)) {
                    return error("Collision");
                }
                if (ore_rolling_detail::is_hole(destination)) {
                    if (destination - U'A' + U'a' == item) {
                        ++A;
                    }
                } else {
                    if (destination != U'.') {
                        throw std::logic_error("Expected an empty cell");
                    }
                    destination = item;
                }
                break;
            }
            case Action::Type::Roll: {
                char32_t& current = cs.at(position.first).at(position.second);
                if (!ore_rolling_detail::is_item(current)) {
                    return error("No item to roll");
                }
                const char32_t item = current;
                current = U'.';
                auto cursor = position;
                for (;;) {
                    const std::pair<std::size_t, std::size_t> next{
                        cursor.first + delta_row, cursor.second + delta_column};
                    if (next.first >= input.N || next.second >= input.N ||
                        ore_rolling_detail::is_item(cs.at(next.first).at(next.second))) {
                        cs.at(cursor.first).at(cursor.second) = item;
                        break;
                    }
                    const char32_t destination = cs.at(next.first).at(next.second);
                    if (ore_rolling_detail::is_hole(destination)) {
                        if (destination - U'A' + U'a' == item) {
                            ++A;
                        }
                        break;
                    }
                    cursor = next;
                }
                break;
            }
        }
        observe(std::as_const(cs), std::as_const(position), K, A);
    }
    const double score = A == K
        ? 1e6 * (1.0 + std::log2(1e4 / static_cast<double>(out.size())))
        : 1e6 * static_cast<double>(A) / static_cast<double>(K);
    return {ore_rolling_detail::rounded_score(score), std::string{}, {}};
}

inline std::tuple<std::int64_t, std::string, std::monostate>
compute_score_details(const Input& input, std::span<const Action> out) {
    return compute_score_details_observed(input, out, ahcvis_observer_detail::Noop{});
}

inline std::pair<std::int64_t, std::string>
compute_score(const Input& input, const Output& output) {
    auto [score, error, details] = compute_score_details(input, output.out);
    static_cast<void>(details);
    if (!error.empty()) {
        score = 0;
    }
    return {score, std::move(error)};
}
