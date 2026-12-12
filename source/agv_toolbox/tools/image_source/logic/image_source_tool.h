/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: image_source_tool.h
 *   Copyright (c) 2026 scofieldzhu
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
#ifndef __agv_toolbox_image_source_tool_h__
#define __agv_toolbox_image_source_tool_h__

#include <QImage>
#include <mutex>
#include <string>
#include <vector>
#include "agile_vision/core/tool.h"
#include "image_source_tool_contract.h"
#include "image_source_tool_interface.h"

namespace agv::toolbox::image_source {

    /// @brief 图像源工具：从本地文件夹按格式读取图像序列，逐帧输出图像数据与序号信息。
    /// 图像解码使用 Qt QImage（本工具逻辑插件显式依赖 Qt6::Gui，其余逻辑插件仍保持 Qt-free）。
    class ImageSourceTool : public agv::core::Tool, public ImageSourceToolInterface
    {
    public:
        std::string getClsGuid()const override;
        // ImageSourceToolInterface 实现
        agv::core::Tool* tool() override{ return this; }
        void setFolder(const std::string& value) override;
        std::string folder() const override;
        void setFormat(const std::string& value) override;
        std::string format() const override;
        ImageSourceTool(const std::string& iid);
        ~ImageSourceTool() override;

    private:
        bool requestOutputData(agv::core::ExecutionScope& scope) override;
        std::vector<std::string> image_files_;
        size_t cursor_ = 0;
        std::string last_folder_;
        std::string last_format_;
        std::mutex mutex_;
    };

}

#endif
