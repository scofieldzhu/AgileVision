/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: image_source_tool_contract.h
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
#ifndef __agv_toolbox_image_source_tool_contract_h__
#define __agv_toolbox_image_source_tool_contract_h__

/// @brief ImageSourceTool 的逻辑插件“接口定义”（纯头文件契约）。
/// GUI 插件只依赖本契约：按 kClsId 与逻辑插件配对、取显示名与引脚/属性 key。

namespace agv::toolbox::image_source {

    inline constexpr const char* kClsId = "image-source-tool";
    inline constexpr const char* kDisplayName = "Image Source Tool";

    // ---- 输出引脚 key ----
    inline constexpr const char* kImage = "Image";                     // 图像数据
    inline constexpr const char* kTotalCount = "TotalCount";           // 总图像个数
    inline constexpr const char* kCurrentFileName = "CurrentFileName"; // 当前文件名
    inline constexpr const char* kCurrentIndex = "CurrentIndex";       // 当前文件序号

    // ---- 属性 key ----
    inline constexpr const char* kFolder = "Folder";
    inline constexpr const char* kFormat = "Format";

}

#endif
