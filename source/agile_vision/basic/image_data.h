/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: image_data.h  
 *   Copyright (c) 2023-2024 scofieldzhu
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

#ifndef __agile_vision_basic_image_data_h__
#define __agile_vision_basic_image_data_h__

#include <cstddef>
#include <cstdint>
#include "agile_vision/basic/basic_typedef.h"
#include "agile_vision/basic/cross_platform.h"

namespace agv {

    /// @brief 像素格式：把「元素类型 + 通道数 + 通道顺序 + 平面布局」收敛为一个枚举。
    /// 新代码应优先用它判断语义；ImageData::type/channel/bits 保留以兼容旧代码。
    enum class PixelFormat : uint16_t
    {
        kUnknown = 0,
        kGray8, kGray16, kGray32F,
        kRGB888, kBGR888, kRGBA8888, kBGRA8888,
        kRGB16, kRGB32F,
        kYUV420P, kNV12
    };

    /// @brief 图像值类型。
    /// data 为借用指针，生命周期由调用方保证；stride/pixel_format/flags 为运行时布局提示，
    /// 默认不参与拓扑持久化（序列化只保留核心元数据），需要保存像素时由上层显式持有。
    struct AGV_PACKED ImageData
    {
        enum DataType
        {
            DT_UNK,
            DT_UCHAR,
            DT_USHORT,
            DT_INT,
            DT_FLOAT
        };
        uint8_t  type = DT_UNK;      // 元素类型（旧字段；新代码建议用 pixel_format）
        uint8_t  channel = 1;        // 通道数（旧字段）
        uint8_t  bits = 8;           // 每元素位宽（旧字段）
        uint8_t  reserved = 0;       // 对齐保留
        uint32_t width = 0;
        uint32_t height = 0;
        uint32_t size = 0;           // 像素有效字节数
        uint32_t stride = 0;         // 每行字节数（含 padding）；0 表示按 width*channel*(bits/8) 连续
        uint16_t pixel_format = 0;   // PixelFormat
        uint16_t flags = 0;          // bit0 planar / bit1 padded / bit2 big-endian
        void*    data = nullptr;     // 借用指针，生命周期由调用方保证

        /// @brief 单个元素字节数（向上取整）。
        size_t ElementBytes()const{ return (static_cast<size_t>(bits) + 7) / 8; }
        /// @brief 每行字节数：stride 优先，否则按宽度推导。
        size_t RowBytes()const{ return stride != 0 ? stride : static_cast<size_t>(width) * channel * ElementBytes(); }
        /// @brief 基础一致性校验（不校验 size 是否足够，避免末行未补齐的合法缓冲被误判）。
        bool IsValid()const
        {
            return type != DT_UNK && width > 0 && height > 0 && channel > 0
                && ElementBytes() > 0 && RowBytes() > 0;
        }
    };

}

#endif
