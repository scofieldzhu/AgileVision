/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: image_source_tool_panel.h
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
#ifndef __agv_toolbox_image_source_tool_panel_h__
#define __agv_toolbox_image_source_tool_panel_h__

#include <QWidget>

class QLineEdit;

namespace agv::toolbox::image_source {

    class ImageSourcePanelController;

    /// @brief ImageSourceTool 的 QWidget 兜底面板（纯视图）：只绑定 ImageSourcePanelController
    /// 暴露的 folder / format 属性与信号，不直接接触 agv::core。
    class ImageSourceToolPanel final : public QWidget
    {
        Q_OBJECT
    public:
        explicit ImageSourceToolPanel(QWidget* parent = nullptr);
        /// @brief 绑定面板 ViewModel；controller 生命周期由调用方保证（随 panel 父子关系释放）。
        void bindController(ImageSourcePanelController* controller);

    private:
        void refreshFromController();
        void browseFolder();

        ImageSourcePanelController* controller_ = nullptr;
        QLineEdit* tool_name_edit_ = nullptr;
        QLineEdit* folder_edit_ = nullptr;
        QLineEdit* format_edit_ = nullptr;
    };

}

#endif
