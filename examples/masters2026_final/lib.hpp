#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <charconv>
#include <cmath>
#include <concepts>
#include <cstddef>
#include <cstdint>
#include <limits>
#include <locale>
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
auto mat(const T& value, std::size_t dimension) {
    return std::vector<T>(dimension, value);
}

template <class T, class... Dimensions>
    requires(sizeof...(Dimensions) > 0)
auto mat(const T& value, std::size_t dimension, Dimensions... dimensions) {
    auto inner = mat(value, static_cast<std::size_t>(dimensions)...);
    return std::vector<decltype(inner)>(dimension, inner);
}

template <class T>
using Result = std::variant<T, std::string>;

template <class T>
struct Range {
    std::optional<T> start;
    std::optional<T> end;
    bool start_inclusive = true;
    bool end_inclusive = false;

    [[nodiscard]] bool contains(const T& value) const {
        return (!start || (start_inclusive ? *start <= value : *start < value)) &&
               (!end || (end_inclusive ? value <= *end : value < *end));
    }

    static Range half_open(T first, T last) {
        return {first, last, true, false};
    }

    static Range inclusive(T first, T last) {
        return {first, last, true, true};
    }

    static Range unbounded() {
        return {std::nullopt, std::nullopt, true, false};
    }
};

namespace converted_detail {

inline std::size_t whitespace_width(std::string_view text, std::size_t position) {
    if (position >= text.size()) {
        return 0;
    }
    const auto first = static_cast<unsigned char>(text[position]);
    if (first == 0x20U || (first >= 0x09U && first <= 0x0dU)) {
        return 1;
    }
    if (position + 1 < text.size() && first == 0xc2U) {
        const auto second = static_cast<unsigned char>(text[position + 1]);
        if (second == 0x85U || second == 0xa0U) {
            return 2;
        }
    }
    if (position + 2 < text.size()) {
        const auto second = static_cast<unsigned char>(text[position + 1]);
        const auto third = static_cast<unsigned char>(text[position + 2]);
        if ((first == 0xe1U && second == 0x9aU && third == 0x80U) ||
            (first == 0xe2U && second == 0x80U &&
             ((third >= 0x80U && third <= 0x8aU) || third == 0xa8U ||
              third == 0xa9U || third == 0xafU)) ||
            (first == 0xe2U && second == 0x81U && third == 0x9fU) ||
            (first == 0xe3U && second == 0x80U && third == 0x80U)) {
            return 3;
        }
    }
    return 0;
}

inline std::string_view trim(std::string_view text) {
    std::size_t first = 0;
    while (first < text.size()) {
        const std::size_t width = whitespace_width(text, first);
        if (width == 0) {
            break;
        }
        first += width;
    }
    std::size_t last = first;
    for (std::size_t position = first; position < text.size();) {
        const std::size_t width = whitespace_width(text, position);
        if (width == 0) {
            last = ++position;
        } else {
            position += width;
        }
    }
    return text.substr(first, last - first);
}

class Tokens {
public:
    explicit Tokens(std::string_view text) : text_(text) {}

    std::optional<std::string_view> next() {
        while (position_ < text_.size()) {
            const std::size_t width = whitespace_width(text_, position_);
            if (width == 0) {
                break;
            }
            position_ += width;
        }
        if (position_ == text_.size()) {
            return std::nullopt;
        }
        const std::size_t first = position_;
        while (position_ < text_.size() && whitespace_width(text_, position_) == 0) {
            ++position_;
        }
        return text_.substr(first, position_ - first);
    }

private:
    std::string_view text_;
    std::size_t position_ = 0;
};

template <class T>
bool parse_value(std::string_view token, T& value) {
    if constexpr (std::is_same_v<T, bool>) {
        if (token == "true" || token == "false") {
            value = token == "true";
            return true;
        }
        return false;
    } else if constexpr (std::is_integral_v<T> || std::is_floating_point_v<T>) {
        if (!token.empty() && token.front() == '+') {
            token.remove_prefix(1);
            if (token.empty() || token.front() == '+' || token.front() == '-') {
                return false;
            }
        }
        if (token.empty()) {
            return false;
        }
        const auto parsed = std::from_chars(token.data(), token.data() + token.size(), value);
        return parsed.ec == std::errc{} && parsed.ptr == token.data() + token.size();
    } else {
        std::istringstream stream{std::string(token)};
        stream.imbue(std::locale::classic());
        stream >> std::noskipws >> value;
        return !stream.fail() && stream.peek() == std::char_traits<char>::eof();
    }
}

template <class T>
std::string display(const T& value) {
    std::ostringstream stream;
    stream.imbue(std::locale::classic());
    stream << std::boolalpha << value;
    return stream.str();
}

class ParseError : public std::runtime_error {
public:
    explicit ParseError(const std::string& reason) : std::runtime_error(reason), message(reason) {}

    std::string message;
};

class ChaCha20Rng {
public:
    explicit ChaCha20Rng(std::uint64_t seed) {
        state_[0] = 0x61707865U;
        state_[1] = 0x3320646eU;
        state_[2] = 0x79622d32U;
        state_[3] = 0x6b206574U;
        for (std::size_t index = 4; index < 12; ++index) {
            seed = seed * UINT64_C(6364136223846793005) +
                   UINT64_C(11634580027462260723);
            const auto mixed = static_cast<std::uint32_t>(((seed >> 18) ^ seed) >> 27);
            state_[index] = std::rotr(mixed, static_cast<int>(seed >> 59));
        }
    }

    std::uint32_t next_u32() {
        if (position_ == buffer_.size()) {
            buffer_ = state_;
            for (int round = 0; round < 10; ++round) {
                quarter(0, 4, 8, 12);
                quarter(1, 5, 9, 13);
                quarter(2, 6, 10, 14);
                quarter(3, 7, 11, 15);
                quarter(0, 5, 10, 15);
                quarter(1, 6, 11, 12);
                quarter(2, 7, 8, 13);
                quarter(3, 4, 9, 14);
            }
            for (std::size_t index = 0; index < buffer_.size(); ++index) {
                buffer_[index] += state_[index];
            }
            if (++state_[12] == 0) {
                ++state_[13];
            }
            position_ = 0;
        }
        return buffer_[position_++];
    }

    std::uint32_t index(std::uint32_t upper) {
        if (upper == 0) {
            throw std::invalid_argument("Empty random range");
        }
        const std::uint32_t zone = (upper << std::countl_zero(upper)) - 1U;
        for (;;) {
            const std::uint64_t product = static_cast<std::uint64_t>(next_u32()) * upper;
            if (static_cast<std::uint32_t>(product) <= zone) {
                return static_cast<std::uint32_t>(product >> 32);
            }
        }
    }

    std::int32_t inclusive(std::int32_t low, std::int32_t high) {
        if (low > high) {
            throw std::invalid_argument("Empty random range");
        }
        const std::uint32_t width = static_cast<std::uint32_t>(high) -
                                    static_cast<std::uint32_t>(low) + 1U;
        if (width == 0) {
            return std::bit_cast<std::int32_t>(next_u32());
        }
        const std::uint32_t value = static_cast<std::uint32_t>(low) + index(width);
        return std::bit_cast<std::int32_t>(value);
    }

    std::int32_t range(std::int32_t low, std::int32_t high) {
        if (low >= high) {
            throw std::invalid_argument("Empty random range");
        }
        return inclusive(low, high - 1);
    }

private:
    void quarter(std::size_t a, std::size_t b, std::size_t c, std::size_t d) {
        buffer_[a] += buffer_[b];
        buffer_[d] = std::rotl(buffer_[d] ^ buffer_[a], 16);
        buffer_[c] += buffer_[d];
        buffer_[b] = std::rotl(buffer_[b] ^ buffer_[c], 12);
        buffer_[a] += buffer_[b];
        buffer_[d] = std::rotl(buffer_[d] ^ buffer_[a], 8);
        buffer_[c] += buffer_[d];
        buffer_[b] = std::rotl(buffer_[b] ^ buffer_[c], 7);
    }

    std::array<std::uint32_t, 16> state_{};
    std::array<std::uint32_t, 16> buffer_{};
    std::size_t position_ = 16;
};

template <class Predicate>
std::size_t choose_filtered(std::size_t first, std::size_t last,
                            Predicate predicate, ChaCha20Rng& rng) {
    std::optional<std::size_t> result;
    std::uint32_t consumed = 0;
    for (std::size_t value = first; value < last; ++value) {
        if (predicate(value)) {
            ++consumed;
            if (rng.index(consumed) == 0) {
                result = value;
            }
        }
    }
    return result.value();
}

inline std::int64_t round_to_int64(double value) {
    const double rounded = std::round(value);
    if (std::isnan(rounded)) {
        return 0;
    }
    if (rounded >= static_cast<double>((std::numeric_limits<std::int64_t>::max)())) {
        return (std::numeric_limits<std::int64_t>::max)();
    }
    if (rounded <= static_cast<double>((std::numeric_limits<std::int64_t>::min)())) {
        return (std::numeric_limits<std::int64_t>::min)();
    }
    return static_cast<std::int64_t>(rounded);
}

} 

template <class T, class R>
Result<T> read(std::optional<std::string_view> token, const R& range) {
    if (!token) {
        return std::string("Unexpected EOF");
    }
    T value{};
    if (!converted_detail::parse_value(*token, value)) {
        return "Parse error: " + std::string(*token);
    }
    if (!range.contains(value)) {
        return "Out of range: " + converted_detail::display(value);
    }
    return value;
}

namespace converted_detail {

template <class T>
T read_required(Tokens& tokens, const Range<T>& range) {
    auto result = read<T>(tokens.next(), range);
    if (const auto* error = std::get_if<std::string>(&result)) {
        throw ParseError(*error);
    }
    return std::get<T>(result);
}

}

using Grid = std::vector<std::vector<std::size_t>>;
using Canvases = std::vector<Grid>;

struct Input {
    std::size_t N;
    std::size_t K;
    std::size_t C;
    Grid g;
};

inline std::ostream& operator<<(std::ostream& stream, const Input& input) {
    stream << input.N << ' ' << input.K << ' ' << input.C << '\n';
    for (std::size_t row = 0; row < input.N; ++row) {
        const auto& values = input.g.at(row);
        for (std::size_t column = 0; column < values.size(); ++column) {
            if (column != 0) {
                stream << ' ';
            }
            stream << values[column];
        }
        stream << '\n';
    }
    return stream;
}

inline Input parse_input(std::string_view text) {
    converted_detail::Tokens tokens(text);
    const auto unrestricted = Range<std::size_t>::unbounded();
    const std::size_t N = converted_detail::read_required(tokens, unrestricted);
    const std::size_t K = converted_detail::read_required(tokens, unrestricted);
    const std::size_t C = converted_detail::read_required(tokens, unrestricted);
    auto g = mat(std::size_t{0}, N, N);
    for (auto& row : g) {
        for (auto& value : row) {
            value = converted_detail::read_required(tokens, unrestricted);
        }
    }
    return {N, K, C, std::move(g)};
}

struct Action {
    struct Paint {
        std::size_t k;
        std::size_t i;
        std::size_t j;
        std::size_t c;
    };

    struct Copy {
        std::size_t k;
        std::size_t h;
        std::size_t r;
        std::int32_t di;
        std::int32_t dj;
    };

    struct Clear {
        std::size_t k;
    };

    std::variant<Paint, Copy, Clear> value;

    Action(Paint paint) : value(paint) {}
    Action(Copy copied) : value(copied) {}
    Action(Clear cleared) : value(cleared) {}
};

struct Output {
    std::vector<Action> out;
};

inline Result<Output> parse_output(const Input& input, std::string_view text) {
    Output output;
    const auto canvas_range = Range<std::size_t>::half_open(0, input.K);
    const auto position_range = Range<std::size_t>::half_open(0, input.N);
    try {
        while (!text.empty()) {
            const std::size_t newline = text.find('\n');
            const auto line = converted_detail::trim(text.substr(0, newline));
            if (newline == std::string_view::npos) {
                text = {};
            } else {
                text.remove_prefix(newline + 1);
            }
            if (line.empty()) {
                continue;
            }
            converted_detail::Tokens tokens(line);
            const int type = converted_detail::read_required(tokens, Range<int>::inclusive(0, 2));
            Action action = Action::Clear{0};
            if (type == 0) {
                const auto k = converted_detail::read_required(tokens, canvas_range);
                const auto i = converted_detail::read_required(tokens, position_range);
                const auto j = converted_detail::read_required(tokens, position_range);
                const auto color = converted_detail::read_required(
                    tokens, Range<std::size_t>::inclusive(0, input.C));
                action = Action::Paint{k, i, j, color};
            } else if (type == 1) {
                const auto k = converted_detail::read_required(tokens, canvas_range);
                const auto h = converted_detail::read_required(tokens, canvas_range);
                const auto rotation = converted_detail::read_required(
                    tokens, Range<std::size_t>::half_open(0, 4));
                const auto n = static_cast<std::int32_t>(input.N);
                const auto shift_range = Range<std::int32_t>::inclusive(1 - n, n - 1);
                const auto di = converted_detail::read_required(tokens, shift_range);
                const auto dj = converted_detail::read_required(tokens, shift_range);
                action = Action::Copy{k, h, rotation, di, dj};
            } else {
                action = Action::Clear{converted_detail::read_required(tokens, canvas_range)};
            }
            if (tokens.next()) {
                return "Extra token: " + std::string(line);
            }
            output.out.push_back(action);
            if (output.out.size() > input.N * input.N) {
                return std::string("Too many actions");
            }
        }
    } catch (const converted_detail::ParseError& error) {
        return error.message;
    }
    return output;
}

inline std::optional<Grid> copy(const Grid& destination, const Grid& source,
                                std::int32_t di, std::int32_t dj) {
    const std::size_t N = destination.size();
    Grid result = destination;
    for (std::size_t i = 0; i < N; ++i) {
        for (std::size_t j = 0; j < N; ++j) {
            if (source.at(i).at(j) != 0) {
                const auto i2 = static_cast<std::size_t>(static_cast<std::int64_t>(i) + di);
                const auto j2 = static_cast<std::size_t>(static_cast<std::int64_t>(j) + dj);
                if (i2 >= N || j2 >= N) {
                    return std::nullopt;
                }
                result.at(i2).at(j2) = source[i][j];
            }
        }
    }
    return result;
}

inline Grid rot(const Grid& source, std::size_t rotations) {
    const std::size_t N = source.size();
    Grid result = source;
    for (std::size_t rotation = 0; rotation < rotations; ++rotation) {
        auto next = mat(std::size_t{0}, N, N);
        for (std::size_t i = 0; i < N; ++i) {
            for (std::size_t j = 0; j < N; ++j) {
                next[i][j] = result.at(N - 1 - j).at(i);
            }
        }
        result = std::move(next);
    }
    return result;
}

inline std::tuple<std::size_t, std::size_t, std::size_t, std::size_t> bb(const Grid& canvas) {
    const std::size_t N = canvas.size();
    std::size_t min_i = N;
    std::size_t max_i = 0;
    std::size_t min_j = N;
    std::size_t max_j = 0;
    for (std::size_t i = 0; i < N; ++i) {
        for (std::size_t j = 0; j < N; ++j) {
            if (canvas.at(i).at(j) != 0) {
                setmin(min_i, i);
                setmax(max_i, i);
                setmin(min_j, j);
                setmax(max_j, j);
            }
        }
    }
    return {min_i, max_i, min_j, max_j};
}

inline Input gen(std::uint64_t seed) {
    converted_detail::ChaCha20Rng rng(seed);
    constexpr std::size_t N = 32;
    const auto K = static_cast<std::size_t>(rng.inclusive(2, 5));
    const auto C = static_cast<std::size_t>(rng.inclusive(2, 4));
    const auto K2 = static_cast<std::size_t>(rng.inclusive(1, static_cast<std::int32_t>(K) * 2));
    auto canvases = mat(std::size_t{0}, K2, N, N);
    canvases[0][N / 2][N / 2] = 1;
    std::vector<std::size_t> sizes(K2, 0);
    sizes[0] = 1;
    const auto check = [](const Grid& canvas) {
        const std::size_t n = canvas.size();
        auto visited = mat(false, n, n);
        bool first = false;
        constexpr std::size_t negative_one = (std::numeric_limits<std::size_t>::max)();
        constexpr std::array<std::pair<std::size_t, std::size_t>, 4> directions{{
            {negative_one, 0}, {1, 0}, {0, negative_one}, {0, 1}
        }};
        for (std::size_t i = 0; i < n; ++i) {
            for (std::size_t j = 0; j < n; ++j) {
                if (canvas[i][j] != 0 && !visited[i][j]) {
                    if (first) {
                        return false;
                    }
                    first = true;
                    std::vector<std::pair<std::size_t, std::size_t>> stack{{i, j}};
                    visited[i][j] = true;
                    while (!stack.empty()) {
                        const auto [row, column] = stack.back();
                        stack.pop_back();
                        for (const auto& [di, dj] : directions) {
                            const std::size_t i2 = row + di;
                            const std::size_t j2 = column + dj;
                            if (i2 < n && j2 < n && canvas[i2][j2] != 0 && !visited[i2][j2]) {
                                visited[i2][j2] = true;
                                stack.emplace_back(i2, j2);
                            }
                        }
                    }
                }
            }
        }
        return true;
    };
    const auto probability = rng.inclusive(2, 5);
    for (;;) {
        const auto k = static_cast<std::size_t>(rng.range(0, static_cast<std::int32_t>(K2)));
        if (rng.range(0, 10) < probability) {
            for (;;) {
                std::size_t i = N / 2;
                std::size_t j = N / 2;
                if (sizes[k] != 0) {
                    i = static_cast<std::size_t>(rng.range(0, static_cast<std::int32_t>(N)));
                    j = static_cast<std::size_t>(rng.range(0, static_cast<std::int32_t>(N)));
                }
                std::vector<std::size_t> counts(C + 1, 0);
                for (const auto& canvas : canvases) {
                    for (const auto& row : canvas) {
                        for (const auto value : row) {
                            ++counts[value];
                        }
                    }
                }
                const auto minimum = *std::min_element(counts.begin() + 1, counts.end());
                const auto color = converted_detail::choose_filtered(
                    1, C + 1, [&](std::size_t value) { return counts[value] == minimum; }, rng);
                Grid candidate = canvases[k];
                candidate[i][j] = color;
                if (check(candidate)) {
                    canvases[k] = std::move(candidate);
                    break;
                }
            }
        } else {
            for (;;) {
                const auto h = converted_detail::choose_filtered(
                    0, K2, [&](std::size_t value) { return sizes[value] > 0; }, rng);
                const auto rotation = static_cast<std::size_t>(rng.range(0, 4));
                const auto source = rot(canvases[h], rotation);
                const auto [min_i, max_i, min_j, max_j] = bb(source);
                const auto di = rng.inclusive(-static_cast<std::int32_t>(min_i),
                                              static_cast<std::int32_t>(N - max_i) - 1);
                const auto dj = rng.inclusive(-static_cast<std::int32_t>(min_j),
                                              static_cast<std::int32_t>(N - max_j) - 1);
                auto candidate = copy(canvases[k], source, di, dj);
                if (candidate && check(*candidate)) {
                    canvases[k] = std::move(*candidate);
                    break;
                }
            }
        }
        sizes[k] = 0;
        for (const auto& row : canvases[k]) {
            sizes[k] += static_cast<std::size_t>(std::count_if(
                row.begin(), row.end(), [](std::size_t value) { return value != 0; }));
        }
        if (sizes[k] >= N * N / 2) {
            return {N, K, C, std::move(canvases[k])};
        }
    }
}

namespace ahcvis_observer_detail {
struct Noop { template<class... T> void operator()(const T&...) const noexcept {} };
}

template<class Observer>
inline std::tuple<std::int64_t, std::string, Canvases>
compute_score_details_observed(const Input& input, std::span<const Action> actions, Observer&& observe) {
    auto canvases = mat(std::size_t{0}, input.K, input.N, input.N);
    observe(std::as_const(canvases));
    for (const auto& action : actions) {
        if (const auto* paint = std::get_if<Action::Paint>(&action.value)) {
            canvases.at(paint->k).at(paint->i).at(paint->j) = paint->c;
        } else if (const auto* copied = std::get_if<Action::Copy>(&action.value)) {
            const auto source = rot(canvases.at(copied->h), copied->r);
            auto candidate = copy(canvases.at(copied->k), source, copied->di, copied->dj);
            if (!candidate) {
                std::ostringstream error;
                error.imbue(std::locale::classic());
                error << "Invalid copy: k=" << copied->k << ", h=" << copied->h
                      << ", r=" << copied->r << ", di=" << copied->di
                      << ", dj=" << copied->dj;
                return {0, error.str(), std::move(canvases)};
            }
            canvases[copied->k] = std::move(*candidate);
        } else {
            const auto& cleared = std::get<Action::Clear>(action.value);
            canvases.at(cleared.k) = mat(std::size_t{0}, input.N, input.N);
        }
        observe(std::as_const(canvases));
    }
    if (canvases.at(0) != input.g) {
        return {0, "Not finished", std::move(canvases)};
    }
    std::size_t colored = 0;
    for (const auto& row : input.g) {
        colored += static_cast<std::size_t>(std::count_if(
            row.begin(), row.end(), [](std::size_t value) { return value != 0; }));
    }
    const double score = 1e6 * (1.0 + std::log2(
        static_cast<double>(colored) / static_cast<double>(actions.size())));
    return {converted_detail::round_to_int64(score), std::string{}, std::move(canvases)};
}

inline std::tuple<std::int64_t, std::string, Canvases>
compute_score_details(const Input& input, std::span<const Action> actions) {
    return compute_score_details_observed(input, actions, ahcvis_observer_detail::Noop{});
}

inline std::pair<std::int64_t, std::string> compute_score(const Input& input, const Output& output) {
    auto [score, error, canvases] = compute_score_details(input, output.out);
    if (!error.empty()) {
        score = 0;
    }
    return {score, std::move(error)};
}
