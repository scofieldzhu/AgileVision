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

#include <functional>
#include <initializer_list>
#include <map>
#include <memory>
#include <mutex>
#include <optional>
#include <span>
#include <string>
#include <vector>
#include "agile_vision/core/sink_pin.h"
#include "agile_vision/core/source_pin.h"
#include "agile_vision/core/tool_property.h"
#include "agile_vision/core/tool_metadata.h"
#include "agile_vision/core/tool_linkage.h"

namespace agv::core {

    class ToolFactory;
    struct ExecutionScope;

    /// @brief 反序列化后待由 Process 统一重连的输入引脚绑定描述。
    struct PinBinding
    {
        std::string sink_key;
        std::string source_iid;
        std::string source_key;
    };

    /// @brief 子类在构造期一次性声明一个 Pin：key + 规格 + 显示名 + 标记。
    struct PinDecl
    {
        PinKey key;
        DataSpec spec;
        String alias{"null"};
        bool optional = false;
        /// @brief optional 输入的 fallback 默认值（可空）；未绑定时经 dataBuffer() 读取。
        PropertyValue default_value;
    };

    /// @brief Tool::run() 写入 kStatusPinKey 输出引脚的状态值。
    enum class ToolStatus : int
    {
        kOk = 0,
        kPinCheckFailed = 1,
        kScopeCancelledOrExpired = 2,
        kRequestOutputDataFailed = 3,
    };

    class AGV_CORE_API Tool 
    {
    public:
        inline static const PinKey kStatusPinKey{"Status"};
        /// @brief 写入前校验：返回 false 时本次写入被拒绝，属性保持原值。
        using PropertyValidator = std::function<bool(const PinKey& key, const PropertyValue& value)>;
        /// @brief 写入成功后的通知：子类在此失效缓存、触发重算等。
        using PropertyChangedHandler = std::function<void(const PinKey& key)>;
        /// @brief 默认入口：无外部作用域时自建一个（脱离 Process 单独运行工具）。
        bool run();
        /// @brief 在给定执行作用域内运行：Process 会把同一个 scope 传给每个工具。
        bool run(ExecutionScope& scope);
        /// @brief 兼容门面：编解码实现位于 TopologyCodec，领域对象不再认识帧格式。
        virtual ByteBuffer serializeToBytes()const;
        virtual size_t loadBytes(ConsBytePtr buffer, size_t size);
        /// @brief 把 sink 绑定到上游源引脚；source 为 nullptr 时解除绑定。
        bool connect(const PinKey& sink_key, SourcePin* source);
        ToolLinkageList collectSinkLinkages()const;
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
        std::optional<bool> propertyBool(const PinKey& key, size_t idx = 0)const;
        std::optional<String> propertyString(const PinKey& key, size_t idx = 0)const;
        MultiStrings propertyStrings(const PinKey& key)const;
        bool setPropertyInt(const PinKey& key, int v, size_t idx = 0);
        bool setPropertyFloat(const PinKey& key, float v, size_t idx = 0);
        bool setPropertyBool(const PinKey& key, bool v, size_t idx = 0);
        bool setPropertyString(const PinKey& key, const String& v, size_t idx = 0);
        bool setPropertyStrings(const PinKey& key, const MultiStrings& values);
        bool resizeProperty(const PinKey& key, size_t size);
        /// @brief 恢复到声明时的默认值；未声明默认值返回 false。
        bool resetProperty(const PinKey& key);
        /// @brief 复杂状态逃生口：以不透明字节承载工具私有结构，框架只负责存取。
        std::optional<ByteBuffer> propertyBytes(const PinKey& key, size_t idx = 0)const;
        bool setPropertyBytes(const PinKey& key, const ByteBuffer& value, size_t idx = 0);
        const SourcePin* getSourcePin(const PinKey& key)const;
        const SinkPin* getSinkPin(const PinKey& key)const;
        const std::string& iid()const{ return iid_; }
        void setName(const String& str);
        [[deprecated("Borrowed string reference; use nameCopy()")]] const auto& name()const{ return name_; }
        /// @brief 在宿主结构锁内（有宿主时）复制显示名，适合跨线程读取。
        String nameCopy()const;
        virtual std::string getClsGuid()const = 0;
        /// @brief 所属 Process（非拥有）：由 Process::appendTool/removeTool 维护，
        /// 控制流工具借此按 iid 解析所在进程的子过程，Pin 变更也用它失效父进程执行计划。
        ProcessPtr hostProcess(){ return host_process_; }
        ConstProcessPtr hostProcess()const { return host_process_; }
        /// @brief 封闭 Pin 布局：ToolFactory 在实例构造完成后调用，工具首次运行/连接时也会自动封闭。
        /// 封闭后 declareSinkPins/declareSourcePins/addSinkPin/addSourcePin 一律拒绝，重复调用幂等。
        void sealPinLayout();
        Tool& operator=(const Tool&) = delete;
        explicit Tool(const std::string& iid);
        Tool(const Tool&) = delete;
        // 引脚/属性字典回指 owner，移动会让既有指针悬垂；Tool 一律由 shared_ptr 持有。
        Tool(Tool&& rhs) = delete;
        virtual ~Tool();

    protected:
        using SinkPinSPtr = std::shared_ptr<SinkPin>;
        using SourcePinSPtr = std::shared_ptr<SourcePin>;
        using SinkPinDict = std::map<PinKey, SinkPinSPtr>;
        using SourcePinDict = std::map<PinKey, SourcePinSPtr>;
        SourcePin* getSourcePin(const PinKey& key);
        SinkPin* getSinkPin(const PinKey& key);    
        bool checkPinDataCompatible()const;
        /// @brief 构造期一次性声明全部输入 Pin；已封闭、空 key、重复 key 或与输出重名时整批拒绝。
        bool declareSinkPins(std::span<const PinDecl> pins);
        bool declareSinkPins(std::initializer_list<PinDecl> pins);
        /// @brief 构造期一次性声明全部输出 Pin；规则同 declareSinkPins。
        bool declareSourcePins(std::span<const PinDecl> pins);
        bool declareSourcePins(std::initializer_list<PinDecl> pins);
        void addSinkPin(const PinKey& key, SinkPinSPtr pin);
        void addSourcePin(const PinKey& key, SourcePinSPtr pin);
        /// @brief 声明一个属性：重复 key 或非法规格返回 false，值容器按 spec 初始化。
        bool declareProperty(const PinKey& key, const DataSpec& spec, const String& alias = String(),
            PropertyEditorHint editor_hint = PropertyEditorHint::kDefault);
        /// @brief 带默认值的声明：默认值仅支持定长标量（Single*），且必须与 spec 类型一致。
        bool declareProperty(const PinKey& key, const DataSpec& spec, const String& alias, int default_value,
            PropertyEditorHint editor_hint = PropertyEditorHint::kDefault);
        bool declareProperty(const PinKey& key, const DataSpec& spec, const String& alias, float default_value,
            PropertyEditorHint editor_hint = PropertyEditorHint::kDefault);
        bool declareProperty(const PinKey& key, const DataSpec& spec, const String& alias, bool default_value,
            PropertyEditorHint editor_hint = PropertyEditorHint::kDefault);
        bool declareProperty(const PinKey& key, const DataSpec& spec, const String& alias, const String& default_value,
            PropertyEditorHint editor_hint = PropertyEditorHint::kDefault);
        /// @brief 安装/替换写入前校验与写入后通知；两个钩子都可为空（默认接受一切、不通知）。
        void setPropertyValidator(PropertyValidator validator);
        void setPropertyChangedHandler(PropertyChangedHandler handler);
        virtual bool requestOutputData(ExecutionScope& scope) = 0;

    private:
        friend class Process;
        friend class TopologyCodec;
        using ToolPropertyUPtr = std::unique_ptr<ToolProperty>;
        using PropertyDict = std::map<PinKey, ToolPropertyUPtr>;
        void setHostProcess(ProcessPtr p);
        /// @brief 执行期配置写入门禁：宿主过程正在执行时拒绝修改属性/名称/回调。
        /// @brief 配置写入串行化：锁住宿主过程结构并重新检查执行状态，返回 false 表示当前不可写。
        bool acquireConfigurationLock(std::unique_lock<std::recursive_mutex>& lock)const;
        ToolProperty* findProperty(const PinKey& key);
        const ToolProperty* findProperty(const PinKey& key)const;
        bool declareProperty(const PinKey& key, const DataSpec& spec, const String& alias, const PropertyValue& default_value,
            PropertyEditorHint editor_hint = PropertyEditorHint::kDefault);
        bool validatePropertyValue(const PinKey& key, const PropertyValue& value)const;
        void notifyPropertyChanged(const PinKey& key);
        PinKey getSourcePinKey(const SourcePin* pin)const;
        std::string iid_;
        String name_ = "unnamed";
        SinkPinDict sink_pins_;
        SourcePinDict source_pins_;
        PropertyDict properties_;
        PropertyValidator property_validator_;
        PropertyChangedHandler property_changed_handler_;
        ProcessPtr host_process_ = nullptr;
        bool layout_sealed_ = false;
    };

}

#endif
