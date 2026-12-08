/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: studio_tool.cpp  
 *   Copyright (c) 2024-2024 scofieldzhu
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

#include "studio_tool.h"
#include "studio_document.h"
#include "studio_pins.h"
#include "agile_vision/core/execution_scope.h"

using agv::core::DataSpec;
using agv::core::DataType;
using agv::core::PinDecl;

namespace agv::studio {

    namespace
    {
        PinDecl MakePin(const StudioPinDef& def, bool input)
        {
            PinDecl decl;
            decl.key = def.key;
            decl.spec = def.type == StudioPinType::kImage ? DataSpec::SingleImage() : DataSpec::SingleFloat();
            decl.alias = def.label;
            decl.optional = input;
            return decl;
        }

        std::vector<PinDecl> MakePins(const std::vector<StudioPinDef>& defs, bool input)
        {
            std::vector<PinDecl> pins;
            pins.reserve(defs.size());
            for(const auto& def : defs){
                pins.push_back(MakePin(def, input));
            }
            return pins;
        }
    }

    StudioTool::StudioTool(ToolKind kind, const std::string& iid, FrameSimulator* simulator)
        : Tool(iid), kind_(kind), simulator_(simulator)
    {
        const StudioToolPins& pins = PinsFor(kind);
        const auto sinks = MakePins(pins.inputs, true);
        const auto sources = MakePins(pins.outputs, false);
        if(!sinks.empty()){
            declareSinkPins(std::span<const PinDecl>(sinks));
        }
        if(!sources.empty()){
            declareSourcePins(std::span<const PinDecl>(sources));
        }
        // 画布布局属于节点自身状态：随拓扑一起持久化，避免工程文件另存一份布局表。
        declareProperty("ui.x", DataSpec::SingleInt(), "Canvas X", 0);
        declareProperty("ui.y", DataSpec::SingleInt(), "Canvas Y", 0);
        declareProperty("ui.title", DataSpec::SingleString(), "Canvas Title", agv::String());
        const ToolSchema* schema = FindSchema(kind);
        if(schema != nullptr){
            declareSchemaProperties(*schema);
        }
    }

    StudioTool::~StudioTool()
    {
    }

    void StudioTool::declareSchemaProperties(const ToolSchema& schema)
    {
        for(const auto& field : schema.fields){
            const agv::String alias(field.label);
            switch(field.editor){
                case EditorKind::kRange:
                    if(field.type == DataType::kInt){
                        declareProperty(field.key, DataSpec::SingleInt(), alias, field.default_int);
                    }else{
                        declareProperty(field.key, DataSpec::SingleFloat(), alias, static_cast<float>(field.default_float));
                    }
                    break;
                case EditorKind::kSwitch:
                    declareProperty(field.key, DataSpec::SingleBool(), alias, field.default_bool);
                    break;
                case EditorKind::kXywh:
                    declareProperty(field.key + ".x", DataSpec::SingleInt(), alias + ".X", field.xywh[0]);
                    declareProperty(field.key + ".y", DataSpec::SingleInt(), alias + ".Y", field.xywh[1]);
                    declareProperty(field.key + ".w", DataSpec::SingleInt(), alias + ".W", field.xywh[2]);
                    declareProperty(field.key + ".h", DataSpec::SingleInt(), alias + ".H", field.xywh[3]);
                    break;
                case EditorKind::kSelect:
                case EditorKind::kText:
                case EditorKind::kTemplate:
                default:
                    declareProperty(field.key, DataSpec::SingleString(), alias, agv::String(field.default_string));
                    break;
            }
        }
    }

    std::string StudioTool::getClsGuid() const
    {
        const ToolSchema* schema = FindSchema(kind_);
        return schema != nullptr ? schema->clsid : std::string();
    }

    bool StudioTool::requestOutputData(agv::core::ExecutionScope& scope)
    {
        if(scope.isCancelled()){
            return false;
        }
        if(simulator_ == nullptr){
            return true;
        }
        switch(kind_){
            case ToolKind::kLocate:
                simulator_->onLocate();
                break;
            case ToolKind::kMeasure:
                simulator_->onMeasure();
                break;
            case ToolKind::kDefect:
                simulator_->onDefect();
                break;
            case ToolKind::kLogic:
                simulator_->onLogic();
                break;
            default:
                break;
        }
        return true;
    }

}
