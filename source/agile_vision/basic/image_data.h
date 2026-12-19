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
#include <memory>
#include <utility>
#include "agile_vision/basic/basic_typedef.h"
#include "agile_vision/basic/cross_platform.h"

namespace agv {

    /// @brief 像素格式：元素类型 + 通道数 + 通道顺序 + 平面布局，用一个枚举收敛。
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

    /// @brief 图像值类型：像素格式 + 各平面视图（interleaved 只用 planes[0]）。
    /// data 为借用指针，生命周期由调用方（或 DataBuffer 的 owner 表）保证；
    /// stride/planes 为运行时布局提示，像素默认不参与拓扑持久化。
    struct AGV_PACKED ImageData
    {
        uint32_t width = 0;
        uint32_t height = 0;
        uint16_t pixel_format = 0;   // PixelFormat
        uint16_t flags = 0;          // bit0 planar / bit1 padded / bit2 big-endian
        uint8_t  plane_count = 1;    // 平面数：1=interleaved，2/3=planar
        uint8_t  reserved[3] = {};   // 对齐保留（保证 planes 8 字节对齐）
        ImagePlane planes[3] = {};   // 每平面视图；interleaved 只用 planes[0]

        /// @brief 由像素格式推导通道数；planar 格式返回 0。
        uint8_t channels()const
        {
            switch(static_cast<PixelFormat>(pixel_format)){
                case PixelFormat::kGray8:
                case PixelFormat::kGray16:
                case PixelFormat::kGray32F:
                    return 1;
                case PixelFormat::kRGB888:
                case PixelFormat::kBGR888:
                case PixelFormat::kRGB16:
                case PixelFormat::kRGB32F:
                    return 3;
                case PixelFormat::kRGBA8888:
                case PixelFormat::kBGRA8888:
                    return 4;
                default:
                    return 0;
            }
        }
        /// @brief 由像素格式推导每元素位宽。
        uint8_t bitDepth()const
        {
            switch(static_cast<PixelFormat>(pixel_format)){
                case PixelFormat::kGray16:
                case PixelFormat::kRGB16:
                    return 16;
                case PixelFormat::kGray32F:
                case PixelFormat::kRGB32F:
                    return 32;
                default:
                    return 8;
            }
        }
        /// @brief 单个元素字节数（向上取整）。
        size_t elementBytes()const{ return (static_cast<size_t>(bitDepth()) + 7) / 8; }
        /// @brief 平面 0 每行字节数：stride 优先，否则按宽度推导。
        size_t rowBytes()const{ return planes[0].stride != 0 ? planes[0].stride : static_cast<size_t>(width) * channels() * elementBytes(); }
        bool isPlanar()const{ return plane_count > 1; }
        size_t planeCount()const{ return plane_count; }

        /// @brief 取第 idx 个平面视图；越界返回空平面。
        ImagePlane plane(size_t idx)const
        {
            if(idx >= plane_count){
                return ImagePlane{};
            }
            return planes[idx];
        }

        /// @brief 基础一致性校验：尺寸、平面数与各平面行宽必须有效。
        bool isValid()const
        {
            if(width == 0 || height == 0 || plane_count == 0 || plane_count > 3){
                return false;
            }
            if(plane_count == 1){
                // interleaved 允许 stride==0（连续布局），由 rowBytes() 按宽度推导。
                return channels() > 0 || planes[0].stride != 0;
            }
            // planar 每个平面都必须显式给出行步长。
            for(uint8_t i = 0; i < plane_count; ++i){
                if(planes[i].stride == 0){
                    return false;
                }
            }
            return true;
        }
    };

    /// @brief 自持有像素所有权的图像视图：image() 中的像素指针由 owner() 保持有效。
    /// 构造时传入调用方持有的 owner（如 shared_ptr<QImage> 或像素缓冲的 shared_ptr），
    /// 句柄复制/移动时共享所有权；跨阶段请通过 DataBuffer/DataBufferSnapshot 的 getImageHandle() 获取。
    class ImageHandle
    {
    public:
        ImageHandle() = default;
        ImageHandle(const ImageData& image, std::shared_ptr<void> owner)
            : image_(image),
              owner_(std::move(owner))
        {
        }
        const ImageData& image()const{ return image_; }
        ImageData& mutableImage(){ return image_; }
        const std::shared_ptr<void>& owner()const{ return owner_; }
        /// @brief 是否真正持有像素所有者；仅元数据或借用视图的 owner 为空。
        bool hasOwner()const{ return owner_ != nullptr; }
    private:
        ImageData image_{};
        std::shared_ptr<void> owner_;
    };

}

#endif
