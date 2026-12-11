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

    /// @brief 单个图像平面的视图（planar 格式如 YUV420P/NV12 会有多个平面）。
    struct ImagePlane
    {
        void*    data = nullptr;   // 平面起始
        uint32_t stride = 0;       // 每行字节数（含 padding）
        uint32_t size = 0;         // 平面有效字节数
    };

    /// @brief 图像值类型。
    /// data/stride/size 表示平面 0（interleaved）；planar 格式用 planes[] 表达各平面。
    /// data 为借用指针，生命周期由调用方（或 DataBuffer 的 owner 表）保证；
    /// stride/pixel_format/flags/planes 为运行时布局提示，默认不参与拓扑持久化。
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
        uint32_t size = 0;           // 平面 0 有效字节数
        uint32_t stride = 0;         // 平面 0 每行字节数（含 padding）；0 表示按 width*channel*(bits/8) 连续
        uint16_t pixel_format = 0;   // PixelFormat
        uint16_t flags = 0;          // bit0 planar / bit1 padded / bit2 big-endian
        void*    data = nullptr;     // 平面 0 借用指针，生命周期由调用方保证
        uint8_t  plane_count = 1;    // 平面数：1=interleaved，2/3=planar
        uint8_t  reserved2[7] = {};  // 对齐保留（保证 planes 8 字节对齐）
        ImagePlane planes[3] = {};   // 每平面视图；interleaved 只用 planes[0]

        /// @brief 单个元素字节数（向上取整）。
        size_t ElementBytes()const{ return (static_cast<size_t>(bits) + 7) / 8; }
        /// @brief 平面 0 每行字节数：stride 优先，否则按宽度推导。
        size_t RowBytes()const{ return stride != 0 ? stride : static_cast<size_t>(width) * channel * ElementBytes(); }
        bool IsPlanar()const{ return plane_count > 1; }
        size_t PlaneCount()const{ return plane_count; }

        /// @brief 取第 idx 个平面视图；interleaved 时用 data/stride/size 兜底。
        ImagePlane Plane(size_t idx)const
        {
            if(idx >= plane_count){
                return ImagePlane{};
            }
            if(idx == 0 && planes[0].data == nullptr && data != nullptr){
                return ImagePlane{data, stride, size};
            }
            return planes[idx];
        }

        /// @brief 基础一致性校验：类型、尺寸、通道、平面/行宽必须有效。
        bool IsValid()const
        {
            if(type == DT_UNK || width == 0 || height == 0 || channel == 0
                || plane_count == 0 || plane_count > 3){
                return false;
            }
            if(plane_count == 1){
                return ElementBytes() > 0 && RowBytes() > 0;
            }
            for(uint8_t i = 0; i < plane_count; ++i){
                if(planes[i].stride == 0){
                    return false;
                }
            }
            return true;
        }
    };

}

#endif
