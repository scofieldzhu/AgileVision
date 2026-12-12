/*
 *   AgileVision is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: str_util.cpp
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

#include "str_util.h"
#include "agile_vision/basic/cross_platform.h"
#include "agile_vision/basic/log_service.h"
#include <cstring>
#include <random>
#ifdef PLATFORM_WIN
#include "win_header.h"
#include <objbase.h>
#endif

namespace agv {

    namespace{
        // 解码一个 UTF-8 码点；非法序列返回 false 且不推进游标。
        bool DecodeUtf8(std::string_view utf8, size_t& index, char32_t& code_point)
        {
            if(index >= utf8.size()){
                return false;
            }
            const auto lead = static_cast<unsigned char>(utf8[index]);
            size_t extra = 0;
            char32_t value = 0;
            if(lead < 0x80){
                code_point = lead;
                index += 1;
                return true;
            }else if((lead & 0xE0) == 0xC0){
                extra = 1;
                value = lead & 0x1Fu;
            }else if((lead & 0xF0) == 0xE0){
                extra = 2;
                value = lead & 0x0Fu;
            }else if((lead & 0xF8) == 0xF0){
                extra = 3;
                value = lead & 0x07u;
            }else{
                return false;
            }
            if(index + extra >= utf8.size()){
                return false;
            }
            for(size_t i = 1; i <= extra; ++i){
                const auto next = static_cast<unsigned char>(utf8[index + i]);
                if((next & 0xC0) != 0x80){
                    return false;
                }
                value = (value << 6) | (next & 0x3Fu);
            }
            // 拒绝过长编码、UTF-16 代理区与超出 Unicode 范围的值。
            const char32_t minimum = extra == 1 ? 0x80u : (extra == 2 ? 0x800u : 0x10000u);
            const bool in_surrogate_range = value >= 0xD800u && value <= 0xDFFFu;
            if(value < minimum || value > 0x10FFFFu || in_surrogate_range){
                return false;
            }
            code_point = value;
            index += extra + 1;
            return true;
        }

        void AppendUtf8CodePoint(std::string& out, char32_t code_point)
        {
            if(code_point <= 0x7Fu){
                out.push_back(static_cast<char>(code_point));
            }else if(code_point <= 0x7FFu){
                out.push_back(static_cast<char>(0xC0u | (code_point >> 6)));
                out.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
            }else if(code_point <= 0xFFFFu){
                out.push_back(static_cast<char>(0xE0u | (code_point >> 12)));
                out.push_back(static_cast<char>(0x80u | ((code_point >> 6) & 0x3Fu)));
                out.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
            }else{
                out.push_back(static_cast<char>(0xF0u | (code_point >> 18)));
                out.push_back(static_cast<char>(0x80u | ((code_point >> 12) & 0x3Fu)));
                out.push_back(static_cast<char>(0x80u | ((code_point >> 6) & 0x3Fu)));
                out.push_back(static_cast<char>(0x80u | (code_point & 0x3Fu)));
            }
        }

        void AppendWideCodePoint(std::wstring& out, char32_t code_point)
        {
            if constexpr(sizeof(wchar_t) == 4){
                out.push_back(static_cast<wchar_t>(code_point));
            }else{
                if(code_point <= 0xFFFFu){
                    out.push_back(static_cast<wchar_t>(code_point));
                }else{
                    const char32_t offset = code_point - 0x10000u;
                    out.push_back(static_cast<wchar_t>(0xD800u + (offset >> 10)));
                    out.push_back(static_cast<wchar_t>(0xDC00u + (offset & 0x3FFu)));
                }
            }
        }

    #ifdef PLATFORM_WIN
        // 两段式转换：先量长度再写入。缓冲区严格按量得的长度分配，避免把结尾的 NUL 带进结果。
        std::string ConvertWithCodePage(UINT from_code_page, UINT to_code_page, std::string_view source)
        {
            if(source.empty()){
                return {};
            }
            const int source_size = static_cast<int>(source.size());
            const int wide_size = ::MultiByteToWideChar(from_code_page, 0, source.data(), source_size, nullptr, 0);
            if(wide_size <= 0){
                return {};
            }
            std::wstring wide(static_cast<size_t>(wide_size), L'\0');
            if(::MultiByteToWideChar(from_code_page, 0, source.data(), source_size, wide.data(), wide_size) != wide_size){
                return {};
            }
            const int byte_size = ::WideCharToMultiByte(to_code_page, 0, wide.data(), wide_size, nullptr, 0, nullptr, nullptr);
            if(byte_size <= 0){
                return {};
            }
            std::string result(static_cast<size_t>(byte_size), '\0');
            if(::WideCharToMultiByte(to_code_page, 0, wide.data(), wide_size, result.data(), byte_size, nullptr, nullptr) != byte_size){
                return {};
            }
            return result;
        }
    #endif
    }

    std::wstring ToWide(std::string_view utf8)
    {
        std::wstring wide;
        wide.reserve(utf8.size());
        size_t index = 0;
        while(index < utf8.size()){
            char32_t code_point = 0;
            if(!DecodeUtf8(utf8, index, code_point)){
                AGV_LOG_ERROR("ToWide failed: invalid UTF-8 at offset {}", index);
                return {};
            }
            AppendWideCodePoint(wide, code_point);
        }
        return wide;
    }

    std::string ToUtf8(std::wstring_view wide)
    {
        std::string utf8;
        utf8.reserve(wide.size());
        for(size_t i = 0; i < wide.size(); ++i){
            char32_t code_point = static_cast<char32_t>(static_cast<std::make_unsigned_t<wchar_t>>(wide[i]));
            if constexpr(sizeof(wchar_t) == 2){
                if(code_point >= 0xD800u && code_point <= 0xDBFFu){
                    if(i + 1 >= wide.size()){
                        AGV_LOG_ERROR("ToUtf8 failed: truncated surrogate pair at index {}", i);
                        return {};
                    }
                    const auto low = static_cast<char32_t>(static_cast<std::make_unsigned_t<wchar_t>>(wide[i + 1]));
                    if(low < 0xDC00u || low > 0xDFFFu){
                        AGV_LOG_ERROR("ToUtf8 failed: invalid low surrogate at index {}", i + 1);
                        return {};
                    }
                    code_point = 0x10000u + ((code_point - 0xD800u) << 10) + (low - 0xDC00u);
                    i += 1;
                }else if(code_point >= 0xDC00u && code_point <= 0xDFFFu){
                    AGV_LOG_ERROR("ToUtf8 failed: unexpected low surrogate at index {}", i);
                    return {};
                }
            }
            if(code_point > 0x10FFFFu){
                AGV_LOG_ERROR("ToUtf8 failed: code point out of range at index {}", i);
                return {};
            }
            AppendUtf8CodePoint(utf8, code_point);
        }
        return utf8;
    }

    std::string AcpToUtf8(std::string_view acp)
    {
    #ifdef PLATFORM_WIN
        return ConvertWithCodePage(CP_ACP, CP_UTF8, acp);
    #else
        AGV_LOG_ERROR("AcpToUtf8 failed: local code page is Windows-only, size={}", acp.size());
        return {};
    #endif
    }

    std::string Utf8ToAcp(std::string_view utf8)
    {
    #ifdef PLATFORM_WIN
        return ConvertWithCodePage(CP_UTF8, CP_ACP, utf8);
    #else
        AGV_LOG_ERROR("Utf8ToAcp failed: local code page is Windows-only, size={}", utf8.size());
        return {};
    #endif
    }

    void ToLowerAscii(std::string& text)
    {
        for(auto& ch : text){
            const auto byte = static_cast<unsigned char>(ch);
            if(byte >= 'A' && byte <= 'Z'){
                ch = static_cast<char>(byte - 'A' + 'a');
            }
        }
    }

    void ToUpperAscii(std::string& text)
    {
        for(auto& ch : text){
            const auto byte = static_cast<unsigned char>(ch);
            if(byte >= 'a' && byte <= 'z'){
                ch = static_cast<char>(byte - 'a' + 'A');
            }
        }
    }

    std::string NewUid()
    {
        unsigned char bytes[16] = {};
    #ifdef PLATFORM_WIN
        GUID guid = {};
        if(::CoCreateGuid(&guid) != S_OK){
            AGV_LOG_ERROR("NewUid failed: CoCreateGuid returned a failure HRESULT");
            return {};
        }
        std::memcpy(bytes, &guid, sizeof(bytes));
    #else
        std::random_device device;
        for(auto& byte : bytes){
            byte = static_cast<unsigned char>(device());
        }
    #endif
        // RFC 4122 v4：版本位固定 4，变体位固定 10xx。
        bytes[6] = static_cast<unsigned char>((bytes[6] & 0x0Fu) | 0x40u);
        bytes[8] = static_cast<unsigned char>((bytes[8] & 0x3Fu) | 0x80u);
        static constexpr char kHexDigits[] = "0123456789abcdef";
        std::string uid;
        uid.reserve(36);
        for(size_t i = 0; i < sizeof(bytes); ++i){
            if(i == 4 || i == 6 || i == 8 || i == 10){
                uid.push_back('-');
            }
            uid.push_back(kHexDigits[bytes[i] >> 4]);
            uid.push_back(kHexDigits[bytes[i] & 0x0Fu]);
        }
        return uid;
    }
}
