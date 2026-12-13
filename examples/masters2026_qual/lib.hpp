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
#include <optional>
#include <ostream>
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
inline bool setmin(T& target, const T& value) {
    if (target > value) {
        target = value;
        return true;
    }
    return false;
}

template <class T>
inline bool setmax(T& target, const T& value) {
    if (target < value) {
        target = value;
        return true;
    }
    return false;
}

template <class T>
inline std::vector<T> mat(std::initializer_list<T> values) {
    return std::vector<T>(values);
}

template <class T, class... Dimensions>
inline auto mat(const T& value, std::size_t count, Dimensions... dimensions) {
    if constexpr (sizeof...(dimensions) == 0) {
        return std::vector<T>(count, value);
    } else {
        auto row = mat(value, static_cast<std::size_t>(dimensions)...);
        return std::vector<decltype(row)>(count, row);
    }
}

template <class T>
using Result = std::variant<T, std::string>;

template <class T>
struct RangeBounds {
    std::optional<T> lower;
    std::optional<T> upper;
    bool lower_inclusive = true;
    bool upper_inclusive = false;

    bool contains(const T& value) const {
        if (lower && !(lower_inclusive ? value >= *lower : value > *lower)) {
            return false;
        }
        if (upper && !(upper_inclusive ? value <= *upper : value < *upper)) {
            return false;
        }
        return true;
    }
};

namespace patrol_detail {

inline std::pair<char32_t, std::size_t> decode_utf8(std::string_view text,
                                                std::size_t position) {
    const auto first = static_cast<unsigned char>(text[position]);
    if (first < 0x80U) {
        return {static_cast<char32_t>(first), 1};
    }
    std::size_t length = 0;
    char32_t value = 0;
    if (first >= 0xC2U && first <= 0xDFU) {
        length = 2;
        value = static_cast<char32_t>(first & 0x1FU);
    } else if (first >= 0xE0U && first <= 0xEFU) {
        length = 3;
        value = static_cast<char32_t>(first & 0x0FU);
    } else if (first >= 0xF0U && first <= 0xF4U) {
        length = 4;
        value = static_cast<char32_t>(first & 0x07U);
    } else {
        return {U'\uFFFD', 1};
    }
    if (text.size() - position < length) {
        return {U'\uFFFD', 1};
    }
    for (std::size_t offset = 1; offset < length; ++offset) {
        const auto next = static_cast<unsigned char>(text[position + offset]);
        if ((next & 0xC0U) != 0x80U) {
            return {U'\uFFFD', 1};
        }
        value = (value << 6) | static_cast<char32_t>(next & 0x3FU);
    }
    if ((length == 3 && value < 0x800U) ||
        (length == 4 && value < 0x10000U) || value > 0x10FFFFU ||
        (value >= 0xD800U && value <= 0xDFFFU)) {
        return {U'\uFFFD', 1};
    }
    return {value, length};
}

inline bool is_whitespace(char32_t value) {
    return (value >= U'\t' && value <= U'\r') || value == U' ' ||
           value == 0x85U || value == 0xA0U || value == 0x1680U ||
           (value >= 0x2000U && value <= 0x200AU) || value == 0x2028U ||
           value == 0x2029U || value == 0x202FU || value == 0x205FU ||
           value == 0x3000U;
}

class Tokens {
public:
    explicit Tokens(std::string_view text) : text_(text) {}

    std::optional<std::string_view> next() {
        while (position_ < text_.size()) {
            const auto [value, length] = decode_utf8(text_, position_);
            if (!is_whitespace(value)) {
                break;
            }
            position_ += length;
        }
        if (position_ == text_.size()) {
            return std::nullopt;
        }
        const std::size_t begin = position_;
        while (position_ < text_.size()) {
            const auto [value, length] = decode_utf8(text_, position_);
            if (is_whitespace(value)) {
                break;
            }
            position_ += length;
        }
        return text_.substr(begin, position_ - begin);
    }

private:
    std::string_view text_;
    std::size_t position_ = 0;
};

template <class T>
inline bool parse_value(std::string_view token, T& value) {
    if constexpr (std::is_same_v<T, char>) {
        if (token.size() != 1) {
            return false;
        }
        value = token.front();
        return true;
    } else if constexpr (std::is_same_v<T, char32_t>) {
        if (token.empty()) {
            return false;
        }
        const auto [character, length] = decode_utf8(token, 0);
        if (length != token.size()) {
            return false;
        }
        value = character;
        return true;
    } else if constexpr (std::is_same_v<T, bool>) {
        if (token == "true") {
            value = true;
            return true;
        }
        if (token == "false") {
            value = false;
            return true;
        }
        return false;
    } else if constexpr (std::is_arithmetic_v<T>) {
        if (token.empty()) {
            return false;
        }
        if (token.front() == '+') {
            token.remove_prefix(1);
            if (token.empty() || token.front() == '+' || token.front() == '-') {
                return false;
            }
        }
        const auto result = std::from_chars(token.data(), token.data() + token.size(), value);
        return result.ec == std::errc{} && result.ptr == token.data() + token.size();
    } else {
        std::istringstream stream{std::string(token)};
        stream >> std::noskipws >> value;
        return !stream.fail() && stream.peek() == std::char_traits<char>::eof();
    }
}

template <class T>
inline std::string display_value(const T& value, std::string_view token) {
    if constexpr (std::is_same_v<T, char32_t>) {
        return std::string(token);
    } else {
        std::ostringstream stream;
        stream << std::boolalpha << value;
        return stream.str();
    }
}

struct ParseError {
    std::string message;
};

class ChaCha20Rng {
public:
    explicit ChaCha20Rng(std::uint64_t seed) {
        for (auto& word : key_) {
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
        return low | (high << 32);
    }

    std::int32_t range32(std::int32_t low, std::int32_t high) {
        const std::uint32_t range = static_cast<std::uint32_t>(high) -
                                    static_cast<std::uint32_t>(low) + 1U;
        if (range == 0) {
            return std::bit_cast<std::int32_t>(next_u32());
        }
        const std::uint32_t zone = (range << std::countl_zero(range)) - 1U;
        for (;;) {
            const std::uint64_t product = static_cast<std::uint64_t>(next_u32()) * range;
            if (static_cast<std::uint32_t>(product) <= zone) {
                const auto result = static_cast<std::uint32_t>(low) +
                                    static_cast<std::uint32_t>(product >> 32);
                return std::bit_cast<std::int32_t>(result);
            }
        }
    }

    std::int64_t range64(std::int64_t low, std::int64_t high) {
        const std::uint64_t range = static_cast<std::uint64_t>(high) -
                                    static_cast<std::uint64_t>(low) + UINT64_C(1);
        if (range == 0) {
            return std::bit_cast<std::int64_t>(next_u64());
        }
        const std::uint64_t zone = (range << std::countl_zero(range)) - UINT64_C(1);
        for (;;) {
            const auto [upper, lower] = multiply_wide(next_u64(), range);
            if (lower <= zone) {
                return std::bit_cast<std::int64_t>(static_cast<std::uint64_t>(low) + upper);
            }
        }
    }

private:
    static std::pair<std::uint64_t, std::uint64_t> multiply_wide(std::uint64_t left,
                                                              std::uint64_t right) {
        constexpr std::uint64_t mask = UINT64_C(0xFFFFFFFF);
        const std::uint64_t left_low = left & mask;
        const std::uint64_t left_high = left >> 32;
        const std::uint64_t right_low = right & mask;
        const std::uint64_t right_high = right >> 32;
        const std::uint64_t bottom = left_low * right_low;
        const std::uint64_t middle = left_high * right_low + (bottom >> 32);
        const std::uint64_t merged = (middle & mask) + left_low * right_high;
        const std::uint64_t upper = left_high * right_high + (middle >> 32) + (merged >> 32);
        const std::uint64_t lower = (merged << 32) | (bottom & mask);
        return {upper, lower};
    }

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
            static_cast<std::uint32_t>(counter_), static_cast<std::uint32_t>(counter_ >> 32),
            0, 0};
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
        for (std::size_t index = 0; index < buffer_.size(); ++index) {
            buffer_[index] = words[index] + state[index];
        }
        ++counter_;
        index_ = 0;
    }

    std::array<std::uint32_t, 8> key_{};
    std::uint64_t counter_ = 0;
    std::array<std::uint32_t, 16> buffer_{};
    std::size_t index_ = 16;
};

}

template <class T>
inline Result<T> read(std::optional<std::string_view> token, const RangeBounds<T>& range) {
    if (!token) {
        return std::string("Unexpected EOF");
    }
    T value{};
    if (!patrol_detail::parse_value(*token, value)) {
        return std::string("Parse error: ") + std::string(*token);
    }
    if (!range.contains(value)) {
        return std::string("Out of range: ") + patrol_detail::display_value(value, *token);
    }
    return Result<T>{std::in_place_index<0>, value};
}

namespace patrol_detail {

template <class T>
inline T take(Tokens& tokens, const RangeBounds<T>& range = {}) {
    auto result = read<T>(tokens.next(), range);
    if (const auto* error = std::get_if<1>(&result)) {
        throw ParseError{*error};
    }
    return std::get<0>(result);
}

}

struct Input {
    std::size_t N = 0;
    std::int64_t AK = 0;
    std::int64_t AM = 0;
    std::int64_t AW = 0;
    std::vector<std::vector<char>> wall_v;
    std::vector<std::vector<char>> wall_h;
};

inline std::ostream& operator<<(std::ostream& stream, const Input& input) {
    stream << input.N << ' ' << input.AK << ' ' << input.AM << ' ' << input.AW << '\n';
    for (std::size_t row = 0; row < input.N; ++row) {
        for (const char value : input.wall_v[row]) {
            stream << value;
        }
        stream << '\n';
    }
    for (std::size_t row = 0; row + 1 < input.N; ++row) {
        for (const char value : input.wall_h[row]) {
            stream << value;
        }
        stream << '\n';
    }
    return stream;
}

inline Input parse_input(std::string_view text) {
    patrol_detail::Tokens tokens(text);
    try {
        Input input;
        input.N = patrol_detail::take<std::size_t>(tokens);
        input.AK = patrol_detail::take<std::int64_t>(tokens);
        input.AM = patrol_detail::take<std::int64_t>(tokens);
        input.AW = patrol_detail::take<std::int64_t>(tokens);
        auto read_rows = [&tokens](std::size_t count) {
            std::vector<std::vector<char>> rows;
            rows.reserve(count);
            for (std::size_t row = 0; row < count; ++row) {
                const auto token = tokens.next();
                if (!token) {
                    throw patrol_detail::ParseError{"Unexpected EOF"};
                }
                rows.emplace_back(token->begin(), token->end());
            }
            return rows;
        };
        input.wall_v = read_rows(input.N);
        input.wall_h = read_rows(input.N - 1);
        return input;
    } catch (const patrol_detail::ParseError& error) {
        throw std::runtime_error(error.message);
    }
}

inline constexpr std::array<char, 4> DIR{'U', 'R', 'D', 'L'};
inline constexpr std::array<std::pair<std::size_t, std::size_t>, 4> DIJ{{
    {(std::numeric_limits<std::size_t>::max)(), 0},
    {0, 1},
    {1, 0},
    {0, (std::numeric_limits<std::size_t>::max)()}
}};

struct Robot {
    std::size_t m = 0;
    std::size_t i = 0;
    std::size_t j = 0;
    std::size_t d = 0;
    std::vector<char> a0;
    std::vector<std::size_t> b0;
    std::vector<char> a1;
    std::vector<std::size_t> b1;
};

struct Output {
    std::vector<Robot> robots;
    std::vector<std::vector<char>> wall_v;
    std::vector<std::vector<char>> wall_h;
};

inline Result<Output> parse_output(const Input& input, std::string_view text) {
    patrol_detail::Tokens tokens(text);
    try {
        Output output;
        const auto count = patrol_detail::take<std::size_t>(tokens, {1, input.N * input.N, true, true});
        output.robots.reserve(count);
        for (std::size_t index = 0; index < count; ++index) {
            Robot robot;
            robot.m = patrol_detail::take<std::size_t>(tokens, {1, 4 * input.N * input.N, true, true});
            robot.i = patrol_detail::take<std::size_t>(tokens, {0, input.N});
            robot.j = patrol_detail::take<std::size_t>(tokens, {0, input.N});
            const auto direction = static_cast<char>(patrol_detail::take<char32_t>(tokens, {U'A', U'Z', true, true}));
            const auto found = std::find(DIR.begin(), DIR.end(), direction);
            if (found == DIR.end()) {
                return std::string("Invalid direction: ") + direction;
            }
            robot.d = static_cast<std::size_t>(found - DIR.begin());
            for (std::size_t state = 0; state < robot.m; ++state) {
                const auto action0 = static_cast<char>(patrol_detail::take<char32_t>(tokens, {U'A', U'Z', true, true}));
                if (action0 != 'R' && action0 != 'L' && action0 != 'F') {
                    return std::string("Invalid action: ") + action0;
                }
                robot.a0.push_back(action0);
                robot.b0.push_back(patrol_detail::take<std::size_t>(tokens, {0, robot.m}));
                const auto action1 = static_cast<char>(patrol_detail::take<char32_t>(tokens, {U'A', U'Z', true, true}));
                if (action1 != 'R' && action1 != 'L') {
                    return std::string("Invalid action: ") + action1;
                }
                robot.a1.push_back(action1);
                robot.b1.push_back(patrol_detail::take<std::size_t>(tokens, {0, robot.m}));
            }
            output.robots.push_back(std::move(robot));
        }
        auto read_walls = [&tokens](std::size_t rows, std::size_t columns,
                                   std::string_view name) {
            std::vector<std::vector<char>> walls;
            walls.reserve(rows);
            for (std::size_t row = 0; row < rows; ++row) {
                const auto line = tokens.next();
                if (!line) {
                    throw patrol_detail::ParseError{"Unexpected EOF"};
                }
                if (line->size() != columns || std::any_of(line->begin(), line->end(), [](char value) {
                        return value != '0' && value != '1';
                    })) {
                    throw patrol_detail::ParseError{"Invalid " + std::string(name) + " line: " + std::string(*line)};
                }
                walls.emplace_back(line->begin(), line->end());
            }
            return walls;
        };
        output.wall_v = read_walls(input.N, input.N - 1, "wall_v");
        output.wall_h = read_walls(input.N - 1, input.N, "wall_h");
        if (tokens.next()) {
            return std::string("Extra tokens");
        }
        return Result<Output>{std::in_place_index<0>, std::move(output)};
    } catch (const patrol_detail::ParseError& error) {
        return error.message;
    }
}

inline bool has_wall(const std::vector<std::vector<char>>& wall_v,
                     const std::vector<std::vector<char>>& wall_h,
                     std::size_t i, std::size_t j, std::size_t d) {
    const std::size_t size = wall_v.size();
    const std::size_t i2 = i + DIJ[d].first;
    const std::size_t j2 = j + DIJ[d].second;
    if (i2 >= size || j2 >= size) {
        return true;
    }
    if (i == i2) {
        return wall_v[i][(std::min)(j, j2)] == '1';
    }
    return wall_h[(std::min)(i, i2)][j] == '1';
}

inline Input gen(std::uint64_t seed, std::string_view problem) {
    patrol_detail::ChaCha20Rng rng(seed);
    constexpr std::size_t N = 20;
    std::int64_t AK = 0;
    std::int64_t AM = 0;
    std::int64_t AW = 0;
    if (problem == "A") {
        AM = 1;
        AW = 1000;
    } else if (problem == "B") {
        AK = 1000;
        AM = rng.range64(1, 10);
        AW = rng.range64(1, 10);
    } else if (problem == "C") {
        AK = 1000;
        AM = 1;
        AW = 1000;
    } else {
        throw std::invalid_argument("invalid problem id: " + std::string(problem));
    }
    const std::int32_t X = rng.range32(1, 6);
    const std::int32_t Y = rng.range32(1, 6);
    for (;;) {
        auto wall_v = mat('0', N, N - 1);
        auto wall_h = mat('0', N - 1, N);
        for (std::int32_t index = 0; index < X; ++index) {
            const auto direction = rng.range32(0, 1);
            const auto length = static_cast<std::size_t>(rng.range32(5, 15));
            const auto i = static_cast<std::size_t>(rng.range32(0, static_cast<std::int32_t>(N) - 1));
            const auto j = static_cast<std::size_t>(rng.range32(0, static_cast<std::int32_t>(N) - 2));
            if (direction == 0) {
                const std::size_t begin = i + 1 > length ? i + 1 - length : 0;
                for (std::size_t row = begin; row <= i; ++row) {
                    wall_v[row][j] = '1';
                }
            } else {
                const std::size_t end = (std::min)(i + length - 1, N - 1);
                for (std::size_t row = i; row <= end; ++row) {
                    wall_v[row][j] = '1';
                }
            }
        }
        for (std::int32_t index = 0; index < Y; ++index) {
            const auto direction = rng.range32(0, 1);
            const auto length = static_cast<std::size_t>(rng.range32(5, 15));
            const auto i = static_cast<std::size_t>(rng.range32(0, static_cast<std::int32_t>(N) - 2));
            const auto j = static_cast<std::size_t>(rng.range32(0, static_cast<std::int32_t>(N) - 1));
            if (direction == 0) {
                const std::size_t begin = j + 1 > length ? j + 1 - length : 0;
                for (std::size_t column = begin; column <= j; ++column) {
                    wall_h[i][column] = '1';
                }
            } else {
                const std::size_t end = (std::min)(j + length - 1, N - 1);
                for (std::size_t column = j; column <= end; ++column) {
                    wall_h[i][column] = '1';
                }
            }
        }
        auto visited = mat(false, N, N);
        std::vector<std::pair<std::size_t, std::size_t>> stack{{0, 0}};
        visited[0][0] = true;
        std::size_t num = 0;
        while (!stack.empty()) {
            const auto [i, j] = stack.back();
            stack.pop_back();
            ++num;
            for (std::size_t d = 0; d < 4; ++d) {
                if (!has_wall(wall_v, wall_h, i, j, d)) {
                    const std::size_t i2 = i + DIJ[d].first;
                    const std::size_t j2 = j + DIJ[d].second;
                    if (!visited[i2][j2]) {
                        visited[i2][j2] = true;
                        stack.emplace_back(i2, j2);
                    }
                }
            }
        }
        if (num == N * N) {
            return Input{N, AK, AM, AW, std::move(wall_v), std::move(wall_h)};
        }
    }
}

struct Route {
    std::vector<std::pair<std::size_t, std::size_t>> head;
    std::vector<std::pair<std::size_t, std::size_t>> tail;
};

namespace ahcvis_observer_detail {
struct Noop { template<class... T> void operator()(const T&...) const noexcept {} };
}

template<class Observer>
inline std::tuple<std::int64_t, std::string,
                  std::pair<std::vector<std::vector<bool>>, std::vector<Route>>>
compute_score_details_observed(const Input& input, const Output& output, Observer&& observe) {
    std::vector<Route> routes;
    for (const auto& robot : output.robots) {
        auto visited = mat((std::numeric_limits<std::size_t>::max)(), input.N, input.N,
                           std::size_t{4}, robot.m);
        std::vector<std::pair<std::size_t, std::size_t>> route;
        std::size_t i = robot.i;
        std::size_t j = robot.j;
        std::size_t d = robot.d;
        std::size_t s = 0;
        for (std::size_t t = 0;; ++t) {
            route.emplace_back(i, j);
            observe(routes.size(), t, i, j, d, s, visited[i][j][d][s]);
            if (!setmin(visited[i][j][d][s], t)) {
                const auto begin = static_cast<std::ptrdiff_t>(visited[i][j][d][s]);
                routes.push_back(Route{
                    std::vector<std::pair<std::size_t, std::size_t>>(route.begin(), route.begin() + begin + 1),
                    std::vector<std::pair<std::size_t, std::size_t>>(route.begin() + begin, route.end())});
                break;
            }
            const bool blocked = has_wall(input.wall_v, input.wall_h, i, j, d) ||
                                 has_wall(output.wall_v, output.wall_h, i, j, d);
            const char action = blocked ? robot.a1[s] : robot.a0[s];
            const std::size_t next_state = blocked ? robot.b1[s] : robot.b0[s];
            switch (action) {
            case 'R':
                d = (d + 1) % 4;
                break;
            case 'L':
                d = (d + 3) % 4;
                break;
            case 'F':
                i += DIJ[d].first;
                j += DIJ[d].second;
                break;
            default:
                throw std::logic_error("unreachable");
            }
            s = next_state;
        }
    }
    auto checked = mat(false, input.N, input.N);
    std::size_t num = 0;
    for (const auto& route : routes) {
        for (const auto& [i, j] : route.tail) {
            if (!checked[i][j]) {
                checked[i][j] = true;
                ++num;
            }
        }
    }
    if (num != input.N * input.N) {
        return {0, "Not all cells are patrolled: " + std::to_string(num),
                {std::move(checked), std::move(routes)}};
    }
    const auto K = static_cast<std::int64_t>(output.robots.size());
    std::size_t states = 0;
    for (const auto& robot : output.robots) {
        states += robot.m;
    }
    const auto M = static_cast<std::int64_t>(states);
    std::int64_t W = 0;
    for (const auto& row : output.wall_v) {
        W += static_cast<std::int64_t>(std::count(row.begin(), row.end(), '1'));
    }
    for (const auto& row : output.wall_h) {
        W += static_cast<std::int64_t>(std::count(row.begin(), row.end(), '1'));
    }
    const std::int64_t V = input.AK * (K - 1) + input.AM * M + input.AW * W;
    std::int64_t score = 1;
    const std::int64_t base = input.AK * static_cast<std::int64_t>(input.N * input.N - 1) +
                              input.AM * static_cast<std::int64_t>(input.N * input.N);
    if (V < base) {
        const double rounded = std::round(1e6 * std::log2(static_cast<double>(base) / static_cast<double>(V)));
        std::int64_t increase = 0;
        if (rounded >= static_cast<double>((std::numeric_limits<std::int64_t>::max)())) {
            increase = (std::numeric_limits<std::int64_t>::max)();
        } else if (rounded <= static_cast<double>((std::numeric_limits<std::int64_t>::min)())) {
            increase = (std::numeric_limits<std::int64_t>::min)();
        } else if (!std::isnan(rounded)) {
            increase = static_cast<std::int64_t>(rounded);
        }
        score = std::bit_cast<std::int64_t>(static_cast<std::uint64_t>(score) +
                                           static_cast<std::uint64_t>(increase));
    }
    return {score, std::string{}, {std::move(checked), std::move(routes)}};
}

inline std::tuple<std::int64_t, std::string,
                  std::pair<std::vector<std::vector<bool>>, std::vector<Route>>>
compute_score_details(const Input& input, const Output& output) {
    return compute_score_details_observed(input, output, ahcvis_observer_detail::Noop{});
}

inline std::pair<std::int64_t, std::string> compute_score(const Input& input, const Output& output) {
    auto [score, error, details] = compute_score_details(input, output);
    if (!error.empty()) {
        score = 0;
    }
    return {score, std::move(error)};
}
