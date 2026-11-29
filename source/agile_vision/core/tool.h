/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: tool.h  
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
#ifndef __agile_vision_core_tool_h__
#define __agile_vision_core_tool_h__

#include <cstdint>
#include <functional>
#include <map>
#include <memory>
#include <optional>
#include <string>
#include <vector>
#include "agile_vision/core/input_pin.h"
#include "agile_vision/core/output_pin.h"
#include "agile_vision/core/property.h"
#include "agile_vision/core/tool_metadata.h"
#include "agile_vision/core/process_manager.h"
#include "agile_vision/core/tool_linkage.h"
#include "agile_vision/core/serialization_frame.h"

namespace agv::core {

    class ToolFactory;

    /// @brief 反序列化后待由 Process 统一重连的输入引脚绑定描述。
    struct PinBinding
    {
        std::string consume_pin_key;
        std::string producer_iid;
        std::string produce_pin_key;
        uint32_t data_location = 0;
    };

    class AGV_CORE_API Tool 
    {
    public:
        inline static const PinKey kStatusPinKey{"Status"};
        /// @brief 写入前校验：返回 false 时本次写入被拒绝，属性保持原值。
        using PropertyValidator = std::function<bool(const PinKey& key, const PropertyValue& value)>;
        /// @brief 写入成功后的通知：子类在此失效缓存、触发重算等。
        using PropertyChangedHandler = std::function<void(const PinKey& key)>;
        virtual ByteBuffer serializeToBytes()const;
        /// @brief 递归序列化入口：附带子过程树，ctx 用于深度/节点防护。
        ByteBuffer serializeTree(detail::TopologyContext& ctx)const;
        virtual size_t loadBytes(ConsBytePtr buffer, size_t size);
        /// @brief 加载完整拓扑帧；绑定关系输出到 bindings，由所属 Process 统一重连。
        size_t loadTopologyBytes(ConsBytePtr buffer, size_t size, std::vector<PinBinding>* bindings);
        /// @brief 递归加载入口：解析 Pin、属性与子过程段，子过程在此重建到本 Tool 的 ProcessManager。
        size_t loadTopologyBytes(ConsBytePtr buffer, size_t size, std::vector<PinBinding>* bindings, ToolFactory* factory, detail::TopologyContext& ctx);
        /// @brief 反序列化时按需补齐派生类构造阶段未创建的引脚（仅输入/输出）。
        bool restorePin(const PinKey& key, PinDirection direction, const DataSpec& spec);
        bool setPinConnection(const PinKey& consume_key, const ProduceInfo& pi);
        ToolLinkageList collectPinLinkages()const;
        /// @brief 反射本工具全部 Pin 规格，供 UI 自动生成配置界面。
        std::vector<PinMetadata> pinMetadata()const;
        /// @brief 反射本工具声明的全部属性，与引脚分表。
        std::vector<PropertyMetadata> propertyMetadata()const;
        /// @brief 属性按 key 的通用读写入口：UI/脚本无需知道 Tool 的具体类型。
        size_t propertyCount()const{ return properties_.size(); }
        bool hasProperty(const PinKey& key)const;
        const PropertyDesc* propertyDesc(const PinKey& key)const;
        size_t propertySize(const PinKey& key)const;
        std::optional<int> propertyInt(const PinKey& key, size_t idx = 0)const;
        std::optional<float> propertyFloat(const PinKey& key, size_t idx = 0)const;
        std::optional<String> propertyString(const PinKey& key, size_t idx = 0)const;
        MultiString propertyStrings(const PinKey& key)const;
        bool setPropertyInt(const PinKey& key, int v, size_t idx = 0);
        bool setPropertyFloat(const PinKey& key, float v, size_t idx = 0);
        bool setPropertyString(const PinKey& key, const String& v, size_t idx = 0);
        bool setPropertyStrings(const PinKey& key, const MultiString& values);
        bool resizeProperty(const PinKey& key, size_t size);
        /// @brief 恢复到声明时的默认值；未声明默认值返回 false。
        bool resetProperty(const PinKey& key);
        /// @brief 复杂状态逃生口：以不透明字节承载工具私有结构，框架只负责存取。
        std::optional<ByteBuffer> propertyBytes(const PinKey& key, size_t idx = 0)const;
        bool setPropertyBytes(const PinKey& key, const ByteBuffer& value, size_t idx = 0);
        bool run();
        const OutputPin* getOutputPin(const PinKey& key)const;
        const InputPin* getInputPin(const PinKey& key)const;
        const std::string& iid()const{ return iid_; }
        void setName(const String& str);
        const auto& name()const{ return name_; }
        virtual std::string getClsGuid()const = 0;
        const ProcessManager* getProcessManager()const{ return child_process_manager_.get(); }
        ProcessManager* getMutableProcessManager(){ return child_process_manager_.get(); }
        ProcessPtr joinedProcess(){ return joined_process_; }
        ConstProcessPtr joinedProcess()const { return joined_process_; }
        virtual Tool* clone()const;
        Tool& operator=(const Tool&) = delete;
        explicit Tool(const std::string& iid);
        Tool(const Tool&) = delete;
        // 引脚/属性字典回指 owner，移动会让既有指针悬垂；Tool 一律由 shared_ptr 持有。
        Tool(Tool&& rhs) = delete;
        virtual ~Tool();

    protected:
        using InputPinSPtr = std::shared_ptr<InputPin>;
        using OutputPinSPtr = std::shared_ptr<OutputPin>;
        using InputPinDict = std::map<PinKey, InputPinSPtr>;
        using OutputPinDict = std::map<PinKey, OutputPinSPtr>;
        OutputPin* getOutputPin(const PinKey& key);
        InputPin* getInputPin(const PinKey& key);    
        bool checkPinDataCompatible()const;
        void addInputPin(const PinKey& key, InputPinSPtr pin);
        void addOutputPin(const PinKey& key, OutputPinSPtr pin);
        /// @brief 声明一个属性：重复 key 或非法规格返回 false，值容器按 spec 初始化。
        bool declareProperty(const PinKey& key, const DataSpec& spec, const String& alias = String());
        /// @brief 带默认值的声明：默认值仅支持定长标量（Single*），且必须与 spec 类型一致。
        bool declareProperty(const PinKey& key, const DataSpec& spec, const String& alias, int default_value);
        bool declareProperty(const PinKey& key, const DataSpec& spec, const String& alias, float default_value);
        bool declareProperty(const PinKey& key, const DataSpec& spec, const String& alias, const String& default_value);
        /// @brief 安装/替换写入前校验与写入后通知；两个钩子都可为空（默认接受一切、不通知）。
        void setPropertyValidator(PropertyValidator validator);
        void setPropertyChangedHandler(PropertyChangedHandler handler);
        void autoCreateProcesManager();    
        virtual bool requestOutputData() = 0;

    private:
        friend class Process;
        using ToolPropertyUPtr = std::unique_ptr<ToolProperty>;
        using PropertyDict = std::map<PinKey, ToolPropertyUPtr>;
        void setJoinedProcess(ProcessPtr p);
        ToolProperty* findProperty(const PinKey& key);
        const ToolProperty* findProperty(const PinKey& key)const;
        /// @brief 反序列化时补齐属性；也用于把 v1 帧里的旧属性记录（记录类型 2）迁入属性表。
        bool restoreProperty(const PinKey& key, const DataSpec& spec, const String& alias, const ConsBytePtr payload, size_t payload_size);
        bool declareProperty(const PinKey& key, const DataSpec& spec, const String& alias, const PropertyValue& default_value);
        bool validatePropertyValue(const PinKey& key, const PropertyValue& value)const;
        void notifyPropertyChanged(const PinKey& key);
        std::unique_ptr<ProcessManager> child_process_manager_;
        std::string iid_;
        String name_ = "unnamed";
        InputPinDict input_pins_;
        OutputPinDict output_pins_;
        PropertyDict properties_;
        PropertyValidator property_validator_;
        PropertyChangedHandler property_changed_handler_;
        ProcessPtr joined_process_ = nullptr;
    };

}

#endif
