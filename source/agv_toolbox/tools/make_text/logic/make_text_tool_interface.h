/*
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *
 *   File: make_text_tool_interface.h
 *   Copyright (c) 2026 scofieldzhu
 *
 *   MIT License
 */

#ifndef __agv_toolbox_make_text_tool_interface_h__
#define __agv_toolbox_make_text_tool_interface_h__

#include <string>
#include "agile_vision/basic/basic_typedef.h"
#include "make_text_tool_export.h"

namespace agv::core {
    class Tool;
}

namespace agv::toolbox::make_text {

    /// @brief MakeTextTool 的第三方访问接口：只暴露工具语义 API，第三方链接逻辑插件即可调用。
    class AGV_MAKE_TEXT_TOOL_API MakeTextToolInterface
    {
    public:
        virtual ~MakeTextToolInterface() = default;

        /// @brief 底层 Tool 对象（通用引脚/运行操作）。
        virtual agv::core::Tool* tool() = 0;

        /// @brief 格式文本（固定文本 + %d / %f / %s 占位符）。
        virtual void setFormatText(const agv::String& value) = 0;
        virtual agv::String formatText() const = 0;

        /// @brief 数据行数（由 RowData 属性列表长度派生）：1..8；写入时同步调整三张行属性列表。
        virtual void setDataCount(int value) = 0;
        virtual int dataCount() const = 0;

        /// @brief 第 index 行（0-based）的数据链接（"工具名.引脚名"，空串表示未绑定）。
        virtual void setRowData(int index, const agv::String& value) = 0;
        virtual agv::String rowData(int index) const = 0;
        /// @brief 第 index 行（0-based）的编号（1-based 行号）。
        virtual int rowIndex(int index) const = 0;

        /// @brief 第 index 行（0-based）的格式符，如 "%d" / "%f" / "%.2f" / "%s"。
        virtual void setRowFormat(int index, const agv::String& value) = 0;
        virtual agv::String rowFormat(int index) const = 0;

        /// @brief 是否将生成的文本写入日志栏。
        virtual void setWriteLog(bool value) = 0;
        virtual bool writeLog() const = 0;
    };

    /// @brief 从 Tool* 获取 MakeTextToolInterface；非本工具返回 nullptr。
    AGV_MAKE_TEXT_TOOL_API MakeTextToolInterface* AsMakeTextToolInterface(agv::core::Tool* tool);

}

#endif
