/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: core_typedef.h  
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

#ifndef __agile_vision_core_typedef_h__
#define __agile_vision_core_typedef_h__

#include <memory>
#include <string>
#include <utility>
#include "agile_vision/basic/image_data.h"
#include "agile_vision/core/core_export.h"

namespace agv {
    class DynamicLibraryLoader;
}

namespace agv::core {

    /// @brief 引脚/属性数据的主类型。kUnk=0 为未赋值/非法哨兵，其余成员按声明顺序对应 1..6。
    enum class DataType
    {
        kUnk,
        kInt,
        kFloat,
        kString,
        kBytes,
        kImage,
        kBool
    };

    /// @brief 引脚方向。属性不是引脚，不属于该枚举；帧内的记录类型见 serialization_frame.h。
    enum class PinDirection
    {
        kIn,
        kOut
    };

    /// @brief 过程执行策略；由 Engine::commit 指定，执行始终是异步的。
    enum class ProcessRunMode
    {
        kTopological,      // 默认：稳定拓扑序
        kConfiguredOrder,  // 逃生口：按配置顺序，不判环
        kParallelLayers    // 同层并行、层间屏障
    };

    /// @brief 属性编辑器的 UI 提示；只描述属性面板如何编辑该值，不参与数据类型/Pin 兼容判定。
    enum class PropertyEditorHint : int
    {
        kDefault = 0,
        kFolderPicker = 1,
        kExtensionMultiSelect = 2,
    };

    /// @brief 引脚/属性的键。字典键由 std::map 自己的节点持有，调用方不再需要额外保管字符串。
    using PinKey = std::string;

    constexpr uint32_t kNullId = 0; // null id for wkid_t\wtid_t
    using WkId = uint32_t; //work id for process in engine
    using WkIdList = std::vector<WkId>;

    class DataBuffer;
    struct DataSpec;

    class Tool;

    /// @brief 工具删除器：默认 delete；插件工具改调 DLL 的 DestroyToolInstance，并保活创建它的 DLL。
    struct AGV_CORE_API ToolDeleter
    {
        using DestroyFunc = void(*)(Tool*);
        DestroyFunc destroy = nullptr;
        std::shared_ptr<agv::DynamicLibraryLoader> loader;
        void operator()(Tool* tool) const;
    };

    /// @brief Process 以组合方式独占持有的工具指针。
    using ToolUPtr = std::unique_ptr<Tool, ToolDeleter>;

    /// @brief 构造由 Process 独占持有的工具实例（派生类 → ToolUPtr）。
    template <typename T, typename... Args>
    ToolUPtr MakeTool(Args&&... args)
    {
        auto owned = std::make_unique<T>(std::forward<Args>(args)...);
        return ToolUPtr(owned.release(), ToolDeleter{});
    }

    using ToolPtr = Tool*;
    using ConstToolPtr = const Tool*;

    class Process;
    using ProcessPtr = Process*;
    using ConstProcessPtr = const Process*;

    class SourcePin;
    class SinkPin;
    class ToolProperty;
    class Engine;

} // namespace agv::core

#endif
