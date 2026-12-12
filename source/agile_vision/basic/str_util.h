/*
 *   AgileVision is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: str_util.h
 *   Copyright (c) 2024-2026 scofieldzhu
 *
 *   MIT License
 *
 *   Permission is hereby granted, free of charge, to any person obtaining a copy
 *   of this software and associated documentation files (the "Software"), to deal
 *   in the Software without restriction, including without limitation the rights
 *   to use, copy, modify, merge, publish, distribute, sublicense, and/or sell
 *   copies of the Software, and to permit persons to whom the Software is
 *   furnished to do so, subject to the following conditions:
 *
 *   The above copyright notice and this permission notice shall be included in all
 *   copies or substantial portions of the Software.
 *
 *   THE SOFTWARE IS PROVIDED "AS IS", WITHOUT WARRANTY OF ANY KIND, EXPRESS OR
 *   IMPLIED, INCLUDING BUT NOT LIMITED TO THE WARRANTIES OF MERCHANTABILITY,
 *   FITNESS FOR A PARTICULAR PURPOSE AND NONINFRINGEMENT. IN NO EVENT SHALL THE
 *   AUTHORS OR COPYRIGHT HOLDERS BE LIABLE FOR ANY CLAIM, DAMAGES OR OTHER
 *   LIABILITY, WHETHER IN AN ACTION OF CONTRACT, TORT OR OTHERWISE, ARISING FROM,
 *   OUT OF OR IN CONNECTION WITH THE SOFTWARE OR THE USE OR OTHER DEALINGS IN THE
 *   SOFTWARE.
 */

#ifndef __agile_vision_basic_str_util_h__
#define __agile_vision_basic_str_util_h__

#include <charconv>
#include <cstdint>
#include <optional>
#include <string>
#include <string_view>
#include <type_traits>
#include "agile_vision/basic/basic_export.h"

namespace agv {

    // 数值 -> UTF-8 字符串：to_chars 实现，不受全局 locale 影响。
    // 浮点取“最短且可逆”的表示（读回后与原值按位相等），整数按十进制。
    template <typename T>
    std::string ToString(T value)
    {
        static_assert(std::is_arithmetic_v<T> && !std::is_same_v<T, bool>, "ToString requires an arithmetic type other than bool");
        char buffer[64] = {};
        const auto result = std::to_chars(buffer, buffer + sizeof(buffer), value);
        if(result.ec != std::errc()){
            return {};
        }
        return std::string(buffer, result.ptr);
    }

    // 字符串 -> 数值：必须整串消费完才算成功，前导空白、尾随垃圾、溢出、空串一律返回 nullopt。
    // 与 std::stringstream 不同，这里不做部分解析，也不受全局 locale 影响。
    template <typename T>
    std::optional<T> ParseNumber(std::string_view text)
    {
        static_assert(std::is_arithmetic_v<T> && !std::is_same_v<T, bool>, "ParseNumber requires an arithmetic type other than bool");
        T value = T{};
        const char* const first = text.data();
        const char* const last = text.data() + text.size();
        const auto result = std::from_chars(first, last, value);
        if(result.ec != std::errc() || result.ptr != last){
            return std::nullopt;
        }
        return value;
    }

    [[nodiscard]] inline std::optional<int32_t> ToInt32(std::string_view text) { return ParseNumber<int32_t>(text); }
    [[nodiscard]] inline std::optional<uint32_t> ToUInt32(std::string_view text) { return ParseNumber<uint32_t>(text); }
    [[nodiscard]] inline std::optional<int64_t> ToInt64(std::string_view text) { return ParseNumber<int64_t>(text); }
    [[nodiscard]] inline std::optional<uint64_t> ToUInt64(std::string_view text) { return ParseNumber<uint64_t>(text); }
    [[nodiscard]] inline std::optional<double> ToDouble(std::string_view text) { return ParseNumber<double>(text); }

    // UTF-8 <-> 宽字符：Windows 的 wchar_t 为 UTF-16，Linux 为 UCS-4，两侧都支持（含非 BMP 码点）。
    // 遇到非法序列或孤立代理项返回空字符串并记录日志，不抛异常。
    [[nodiscard]] AGV_BASIC_API std::wstring ToWide(std::string_view utf8);
    [[nodiscard]] AGV_BASIC_API std::string ToUtf8(std::wstring_view wide);

    // 系统本地代码页 <-> UTF-8：本地代码页是 Windows 概念，其它平台返回空字符串并记录日志。
    [[nodiscard]] AGV_BASIC_API std::string AcpToUtf8(std::string_view acp);
    [[nodiscard]] AGV_BASIC_API std::string Utf8ToAcp(std::string_view utf8);

    // 仅转换 ASCII 字母的大小写，UTF-8 多字节序列按字节原样保留；不使用 locale，也不产生未定义行为。
    AGV_BASIC_API void ToLowerAscii(std::string& text);
    AGV_BASIC_API void ToUpperAscii(std::string& text);

    // RFC 4122 v4 UUID，小写规范形式 "8-4-4-4-12"；各平台生成的格式一致，可直接用于字符串比较。
    [[nodiscard]] AGV_BASIC_API std::string NewUid();
}

#endif
