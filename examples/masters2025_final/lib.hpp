#pragma once

#include <algorithm>
#include <array>
#include <bit>
#include <cassert>
#include <charconv>
#include <cmath>
#include <concepts>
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
bool setmin(T& current, const T& value) {
    if (current > value) {
        current = value;
        return true;
    }
    return false;
}

template <class T>
bool setmax(T& current, const T& value) {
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

template <class T, class... Sizes>
auto mat(const T& value, std::size_t count, Sizes... sizes) {
    if constexpr (sizeof...(sizes) == 0) {
        return std::vector<T>(count, value);
    } else {
        auto element = mat(value, static_cast<std::size_t>(sizes)...);
        return std::vector<decltype(element)>(count, element);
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

    static RangeBounds inclusive(T low, T high) {
        return {low, high, true, true};
    }
};

using Point = std::pair<std::int64_t, std::int64_t>;
using Move = std::tuple<Point, Point, Point, Point>;

struct Input {
    std::size_t X = 0;
    std::size_t Y = 0;
    std::size_t Z = 0;
    std::vector<Point> ps;
};

inline std::ostream& operator<<(std::ostream& stream, const Input& input) {
    stream << input.X << ' ' << input.Y << ' ' << input.Z << '\n';
    for (const auto& [x, y] : input.ps) {
        stream << x << ' ' << y << '\n';
    }
    return stream;
}

namespace masters2025_final_detail {

class Tokens {
public:
    explicit Tokens(std::string_view text) : text_(text) {}

    std::optional<std::string_view> next() {
        while (position_ < text_.size()) {
            const std::size_t width = whitespace_width(position_);
            if (width == 0) {
                break;
            }
            position_ += width;
        }
        if (position_ == text_.size()) {
            return std::nullopt;
        }
        const std::size_t begin = position_;
        while (position_ < text_.size() && whitespace_width(position_) == 0) {
            ++position_;
        }
        return text_.substr(begin, position_ - begin);
    }

private:
    std::size_t whitespace_width(std::size_t index) const {
        const auto ch = static_cast<unsigned char>(text_[index]);
        if (ch == 0x20 || (ch >= 0x09 && ch <= 0x0D)) {
            return 1;
        }
        if (index + 1 < text_.size() && ch == 0xC2) {
            const auto second = static_cast<unsigned char>(text_[index + 1]);
            if (second == 0x85 || second == 0xA0) {
                return 2;
            }
        }
        if (index + 2 < text_.size()) {
            const auto second = static_cast<unsigned char>(text_[index + 1]);
            const auto third = static_cast<unsigned char>(text_[index + 2]);
            if ((ch == 0xE1 && second == 0x9A && third == 0x80)
                || (ch == 0xE2 && second == 0x80
                    && ((third >= 0x80 && third <= 0x8A) || third == 0xA8
                        || third == 0xA9 || third == 0xAF))
                || (ch == 0xE2 && second == 0x81 && third == 0x9F)
                || (ch == 0xE3 && second == 0x80 && third == 0x80)) {
                return 3;
            }
        }
        return 0;
    }

    std::string_view text_;
    std::size_t position_ = 0;
};

template <class T>
bool parse_value(std::string_view text, T& value) {
    if constexpr (std::is_same_v<T, bool>) {
        if (text == "true" || text == "false") {
            value = text == "true";
            return true;
        }
        return false;
    } else if constexpr (std::is_integral_v<T> || std::is_floating_point_v<T>) {
        if (!text.empty() && text.front() == '+') {
            text.remove_prefix(1);
            if (!text.empty() && (text.front() == '-' || text.front() == '+')) {
                return false;
            }
        }
        if (text.empty()) {
            return false;
        }
        const auto result = std::from_chars(text.data(), text.data() + text.size(), value);
        return result.ec == std::errc{} && result.ptr == text.data() + text.size();
    } else {
        std::istringstream stream{std::string(text)};
        stream.imbue(std::locale::classic());
        stream >> std::noskipws >> value;
        return !stream.fail() && stream.peek() == std::char_traits<char>::eof();
    }
}

inline std::int64_t rounded_integer(double value) {
    if (std::isnan(value)) {
        return 0;
    }
    value = std::round(value);
    if (value >= static_cast<double>((std::numeric_limits<std::int64_t>::max)())) {
        return (std::numeric_limits<std::int64_t>::max)();
    }
    if (value <= static_cast<double>((std::numeric_limits<std::int64_t>::min)())) {
        return (std::numeric_limits<std::int64_t>::min)();
    }
    return static_cast<std::int64_t>(value);
}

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
        if (position_ == buffer_.size()) {
            refill();
        }
        return buffer_[position_++];
    }

    std::uint64_t next_u64() {
        const std::uint64_t low = next_u32();
        const std::uint64_t high = next_u32();
        return low | (high << 32);
    }

    double uniform() {
        return static_cast<double>(next_u64() >> 11) * 0x1p-53;
    }

    double fraction() {
        return std::bit_cast<double>((next_u64() >> 12) | UINT64_C(0x3ff0000000000000)) - 1.0;
    }

    double open01() {
        return std::bit_cast<double>((next_u64() >> 12) | UINT64_C(0x3ff0000000000000))
            - (1.0 - std::numeric_limits<double>::epsilon() / 2.0);
    }

    std::int32_t range_inclusive(std::int32_t low, std::int32_t high) {
        assert(low <= high);
        const std::uint32_t range = static_cast<std::uint32_t>(high)
            - static_cast<std::uint32_t>(low) + 1U;
        if (range == 0) {
            return std::bit_cast<std::int32_t>(next_u32());
        }
        const std::uint32_t zone = (range << std::countl_zero(range)) - 1U;
        while (true) {
            const std::uint64_t product = static_cast<std::uint64_t>(next_u32()) * range;
            if (static_cast<std::uint32_t>(product) <= zone) {
                const std::uint32_t value = static_cast<std::uint32_t>(low)
                    + static_cast<std::uint32_t>(product >> 32);
                return std::bit_cast<std::int32_t>(value);
            }
        }
    }

    double range_inclusive(double low, double high) {
        constexpr double max_rand = 1.0 - 0x1p-52;
        double scale = (high - low) / max_rand;
        while (scale * max_rand + low > high) {
            scale = std::nextafter(scale, 0.0);
        }
        return fraction() * scale + low;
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
            static_cast<std::uint32_t>(counter_), static_cast<std::uint32_t>(counter_ >> 32),
            0U, 0U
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
        for (std::size_t index = 0; index < buffer_.size(); ++index) {
            buffer_[index] = words[index] + state[index];
        }
        ++counter_;
        position_ = 0;
    }

    std::array<std::uint32_t, 8> key_{};
    std::uint64_t counter_ = 0;
    std::array<std::uint32_t, 16> buffer_{};
    std::size_t position_ = 16;
};

class WeightedIndex {
public:
    explicit WeightedIndex(const std::vector<double>& weights) {
        if (weights.empty()) {
            throw std::invalid_argument("No weights provided");
        }
        double total = weights.front();
        for (std::size_t index = 1; index < weights.size(); ++index) {
            cumulative_.push_back(total);
            total += weights[index];
        }
        if (!(total > 0.0)) {
            throw std::invalid_argument("All weights are zero");
        }
        scale_ = total;
        while (scale_ * (1.0 - 0x1p-52) >= total) {
            scale_ = std::nextafter(scale_, 0.0);
        }
    }

    std::size_t sample(ChaCha20Rng& rng) const {
        const double weight = rng.fraction() * scale_;
        return static_cast<std::size_t>(
            std::upper_bound(cumulative_.begin(), cumulative_.end(), weight) - cumulative_.begin());
    }

private:
    std::vector<double> cumulative_;
    double scale_ = 0.0;
};

}

template <class T, class R>
Result<T> read(std::optional<std::string_view> token, const R& range) {
    if (!token) {
        return std::string("Unexpected EOF");
    }
    T value{};
    if (!masters2025_final_detail::parse_value(*token, value)) {
        return std::string("Parse error: ") + std::string(*token);
    }
    if (!range.contains(value)) {
        std::ostringstream stream;
        stream.imbue(std::locale::classic());
        stream << "Out of range: " << value;
        return stream.str();
    }
    return value;
}

inline Input parse_input(std::string_view text) {
    masters2025_final_detail::Tokens tokens(text);
    auto take = [&tokens]<class T>() -> T {
        auto result = read<T>(tokens.next(), RangeBounds<T>{});
        if (const auto* error = std::get_if<std::string>(&result)) {
            throw std::invalid_argument(*error);
        }
        return std::get<T>(result);
    };
    Input input;
    input.X = take.template operator()<std::size_t>();
    input.Y = take.template operator()<std::size_t>();
    input.Z = take.template operator()<std::size_t>();
    const std::size_t count = input.X + input.Y + input.Z;
    input.ps.reserve(count);
    for (std::size_t index = 0; index < count; ++index) {
        const auto x = take.template operator()<std::int64_t>();
        const auto y = take.template operator()<std::int64_t>();
        input.ps.emplace_back(x, y);
    }
    return input;
}

struct Output {
    std::vector<Move> out;
};

inline Result<Output> parse_output(const Input&, std::string_view text) {
    Output output;
    masters2025_final_detail::Tokens tokens(text);
    const auto range = RangeBounds<std::int64_t>::inclusive(0, 1'000'000);
    while (const auto first = tokens.next()) {
        std::array<std::int64_t, 8> values{};
        for (std::size_t index = 0; index < values.size(); ++index) {
            auto result = read<std::int64_t>(index == 0 ? first : tokens.next(), range);
            if (const auto* error = std::get_if<std::string>(&result)) {
                return *error;
            }
            values[index] = std::get<std::int64_t>(result);
        }
        output.out.emplace_back(Point{values[0], values[1]}, Point{values[2], values[3]},
                                Point{values[4], values[5]}, Point{values[6], values[7]});
        if (output.out.size() > 10'000) {
            return std::string("Too many output");
        }
    }
    return output;
}

inline std::int64_t dist2(Point p, Point q) {
    const std::int64_t dx = p.first - q.first;
    const std::int64_t dy = p.second - q.second;
    return dx * dx + dy * dy;
}

inline double dist(Point p, Point q) {
    return std::sqrt(static_cast<double>(dist2(p, q)));
}

inline std::int64_t orient(Point a, Point b, Point p) {
    const std::int64_t dx1 = b.first - a.first;
    const std::int64_t dy1 = b.second - a.second;
    const std::int64_t dx2 = p.first - a.first;
    const std::int64_t dy2 = p.second - a.second;
    return dx1 * dy2 - dy1 * dx2;
}

inline bool contains(Point p, Point a, Point b, Point c) {
    if (orient(a, b, c) == 0) {
        if (orient(a, b, p) != 0 || orient(a, c, p) != 0) {
            return false;
        }
        const auto min_x = (std::min)({a.first, b.first, c.first});
        const auto max_x = (std::max)({a.first, b.first, c.first});
        const auto min_y = (std::min)({a.second, b.second, c.second});
        const auto max_y = (std::max)({a.second, b.second, c.second});
        return min_x <= p.first && p.first <= max_x && min_y <= p.second && p.second <= max_y;
    }
    const auto c1 = orient(a, b, p);
    const auto c2 = orient(b, c, p);
    const auto c3 = orient(c, a, p);
    return (c1 >= 0 && c2 >= 0 && c3 >= 0) || (c1 <= 0 && c2 <= 0 && c3 <= 0);
}

inline Input gen(std::uint64_t seed, std::string_view problem) {
    masters2025_final_detail::ChaCha20Rng rng(seed);
    Input input;
    if (problem == "A") {
        input.X = 100;
        input.Z = static_cast<std::size_t>(rng.range_inclusive(std::int32_t{10}, std::int32_t{100}));
    } else if (problem == "B") {
        input.X = 100;
        input.Y = 100;
    } else if (problem == "C") {
        input.X = 100;
        input.Y = 100;
        input.Z = static_cast<std::size_t>(rng.range_inclusive(std::int32_t{1}, std::int32_t{100}));
    } else {
        throw std::invalid_argument("Unknown problem: " + std::string(problem));
    }
    auto& ps = input.ps;
    const std::array<std::size_t, 3> counts{input.X, input.Y, input.Z};
    for (std::size_t iteration = 0; iteration < counts.size(); ++iteration) {
        while (true) {
            const auto count = static_cast<std::size_t>(
                rng.range_inclusive(std::int32_t{5}, std::int32_t{10}));
            std::vector<double> weights(count);
            for (auto& weight : weights) {
                weight = rng.uniform();
            }
            std::vector<Point> centers(count);
            for (auto& center : centers) {
                center.first = rng.range_inclusive(std::int32_t{200'000}, std::int32_t{800'000});
                center.second = rng.range_inclusive(std::int32_t{200'000}, std::int32_t{800'000});
            }
            std::vector<std::pair<double, double>> sigma(count);
            for (auto& deviation : sigma) {
                deviation.first = static_cast<double>(
                    rng.range_inclusive(std::int32_t{30'000}, std::int32_t{90'000}));
                deviation.second = static_cast<double>(
                    rng.range_inclusive(std::int32_t{30'000}, std::int32_t{90'000}));
            }
            std::vector<double> theta(count);
            for (auto& angle : theta) {
                angle = rng.range_inclusive(0.0, std::numbers::pi_v<double>);
            }
            const masters2025_final_detail::WeightedIndex distribution(weights);
            const std::size_t target = ps.size() + counts[iteration];
            while (ps.size() < target) {
                const std::size_t index = distribution.sample(rng);
                const auto [sigma_x, sigma_y] = sigma[index];
                const double angle = theta[index];
                const double bx = rng.standard_normal();
                const double by = rng.standard_normal();
                const std::int64_t x = masters2025_final_detail::rounded_integer(
                    static_cast<double>(centers[index].first) + std::cos(angle) * sigma_x * bx
                    - std::sin(angle) * sigma_y * by);
                const std::int64_t y = masters2025_final_detail::rounded_integer(
                    static_cast<double>(centers[index].second) + std::sin(angle) * sigma_x * bx
                    + std::cos(angle) * sigma_y * by);
                const Point point{x, y};
                if (1 <= x && x < 1'000'000 && 1 <= y && y < 1'000'000
                    && std::all_of(ps.begin(), ps.end(), [point](Point other) {
                        return dist2(point, other) >= 1'000'000;
                    })) {
                    ps.push_back(point);
                }
            }
            if (iteration > 0) {
                break;
            }
            std::array<bool, 4> quadrants{};
            for (const auto& [x, y] : ps) {
                quadrants[0] = quadrants[0] || (x <= 400'000 && y <= 400'000);
                quadrants[1] = quadrants[1] || (x <= 400'000 && y >= 600'000);
                quadrants[2] = quadrants[2] || (x >= 600'000 && y <= 400'000);
                quadrants[3] = quadrants[3] || (x >= 600'000 && y >= 600'000);
            }
            if (std::all_of(quadrants.begin(), quadrants.end(), [](bool value) { return value; })) {
                break;
            }
            ps.clear();
        }
    }
    return input;
}

namespace ahcvis_observer_detail {
struct Noop { template<class... T> void operator()(const T&...) const noexcept {} };
}

template<class Observer>
inline std::tuple<std::int64_t, std::string, std::pair<double, std::vector<bool>>>
compute_score_details_observed(const Input& input, std::span<const Move> out, Observer&& observe) {
    const std::size_t total = input.X + input.Y + input.Z;
    std::vector<bool> done(total, false);
    std::size_t sum = input.Z;
    if (out.empty()) {
        return {0, "Empty output", {0.0, std::move(done)}};
    }
    auto [p1, q1, p2, q2] = out.front();
    double time = 0.0;
    observe(time, sum, std::as_const(p1), std::as_const(q1), std::as_const(p2), std::as_const(q2));
    for (std::size_t turn = 1; turn < out.size(); ++turn) {
        const auto& [p1n, q1n, p2n, q2n] = out[turn];
        time += (std::max)(dist(p1, p1n) + dist(q1, q1n), dist(p2, p2n) + dist(q2, q2n));
        for (std::size_t index = 0; index < input.ps.size(); ++index) {
            if (!done[index]
                && (contains(input.ps[index], p1, q1, p1n)
                    || contains(input.ps[index], p1n, q1, q1n))) {
                done[index] = true;
                if (index < input.X) {
                    ++sum;
                } else if (index >= input.X + input.Y) {
                    --sum;
                }
            }
            if (!done[index]
                && (contains(input.ps[index], p2, q2, p2n)
                    || contains(input.ps[index], p2n, q2, q2n))) {
                done[index] = true;
                if (index >= input.X && index < input.X + input.Y) {
                    ++sum;
                } else if (index >= input.X + input.Y) {
                    --sum;
                }
            }
        }
        p1 = p1n;
        q1 = q1n;
        p2 = p2n;
        q2 = q2n;
        observe(time, sum, std::as_const(p1), std::as_const(q1), std::as_const(p2), std::as_const(q2));
    }
    assert(sum <= total);
    const double raw_score = sum == total && time <= 1e8
        ? 1e6 * (1.0 + std::log2(1e8 / time))
        : 1e6 * static_cast<double>(sum) / static_cast<double>(total);
    return {masters2025_final_detail::rounded_integer(raw_score), std::string{},
            {time, std::move(done)}};
}

inline std::tuple<std::int64_t, std::string, std::pair<double, std::vector<bool>>>
compute_score_details(const Input& input, std::span<const Move> out) {
    return compute_score_details_observed(input, out, ahcvis_observer_detail::Noop{});
}

inline std::pair<std::int64_t, std::string> compute_score(const Input& input, const Output& output) {
    auto result = compute_score_details(input, output.out);
    if (!std::get<1>(result).empty()) {
        std::get<0>(result) = 0;
    }
    return {std::get<0>(result), std::move(std::get<1>(result))};
}

namespace masters2025_final_detail {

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

inline double ChaCha20Rng::standard_normal() {
    while (true) {
        const std::uint64_t bits = next_u64();
        const std::size_t index = static_cast<std::size_t>(bits & 0xffU);
        const double u = std::bit_cast<double>((bits >> 12) | UINT64_C(0x4000000000000000)) - 3.0;
        const double value = u * ZIG_NORM_X[index];
        if (std::abs(value) < ZIG_NORM_X[index + 1]) {
            return value;
        }
        if (index == 0) {
            double x = 1.0;
            double y = 0.0;
            while (-2.0 * y < x * x) {
                const double first = open01();
                const double second = open01();
                x = std::log(first) / ZIG_NORM_R;
                y = std::log(second);
            }
            return u < 0.0 ? x - ZIG_NORM_R : ZIG_NORM_R - x;
        }
        if (ZIG_NORM_F[index + 1]
                + (ZIG_NORM_F[index] - ZIG_NORM_F[index + 1]) * uniform()
            < std::exp(-value * value / 2.0)) {
            return value;
        }
    }
}

}
