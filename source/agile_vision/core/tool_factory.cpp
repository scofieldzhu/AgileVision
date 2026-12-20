/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: tool_factory.cpp  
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

#include "tool_factory.h"
#include "agile_vision/basic/log_service.h"
#include "agile_vision/core/tool.h"
#include <algorithm>
#include <exception>

using namespace agv;
using std::filesystem::path;

namespace agv::core {

    namespace
    {
        bool PinMetadataMatches(const PinMetadata& declared, const PinMetadata& actual, std::string* reason)
        {
            auto fail = [&declared, reason](const char* field){
                if(reason != nullptr){
                    *reason = "pin:" + declared.key + " field:" + field + " does not match";
                }
                return false;
            };
            if(declared.direction != actual.direction){
                return fail("direction");
            }
            if(declared.data_type != actual.data_type){
                return fail("data_type");
            }
            if(declared.subtype != actual.subtype){
                return fail("subtype");
            }
            if(declared.array_size != actual.array_size){
                return fail("array_size");
            }
            if(declared.alias != actual.alias){
                return fail("alias");
            }
            if(declared.deprecated != actual.deprecated){
                return fail("deprecated");
            }
            if(declared.optional != actual.optional){
                return fail("optional");
            }
            return true;
        }

        bool PropertyMetadataMatches(const PropertyMetadata& declared, const PropertyMetadata& actual, std::string* reason)
        {
            auto fail = [&declared, reason](const char* field){
                if(reason != nullptr){
                    *reason = "property:" + declared.key + " field:" + field + " does not match";
                }
                return false;
            };
            if(declared.data_type != actual.data_type){
                return fail("data_type");
            }
            if(declared.subtype != actual.subtype){
                return fail("subtype");
            }
            if(declared.array_size != actual.array_size){
                return fail("array_size");
            }
            if(declared.alias != actual.alias){
                return fail("alias");
            }
            // 默认值展示文本由插件自行书写，格式允许与 toText() 不同，不参与一致性校验。
            return true;
        }

        /// @brief 校验插件静态元数据与探针实例实际声明一致（Pin 清单、属性清单、clsid）。
        bool ToolMetadataMatches(const ToolMetadata& declared, const Tool& tool, std::string* reason)
        {
            if(tool.getClsGuid() != declared.clsid){
                if(reason != nullptr){
                    *reason = "instance clsid:" + tool.getClsGuid() + " mismatches declared:" + declared.clsid;
                }
                return false;
            }
            const auto actual_pins = tool.pinMetadata();
            if(actual_pins.size() != declared.pins.size()){
                if(reason != nullptr){
                    *reason = "pin count declared:" + std::to_string(declared.pins.size()) + " actual:" + std::to_string(actual_pins.size());
                }
                return false;
            }
            std::map<std::string, const PinMetadata*> actual_pin_by_key;
            for(const auto& pin : actual_pins){
                actual_pin_by_key[pin.key] = &pin;
            }
            for(const auto& declared_pin : declared.pins){
                const auto it = actual_pin_by_key.find(declared_pin.key);
                if(it == actual_pin_by_key.end()){
                    if(reason != nullptr){
                        *reason = "declared pin:" + declared_pin.key + " is not declared by tool instance";
                    }
                    return false;
                }
                if(!PinMetadataMatches(declared_pin, *it->second, reason)){
                    return false;
                }
            }
            const auto actual_properties = tool.propertyMetadata();
            if(actual_properties.size() != declared.properties.size()){
                if(reason != nullptr){
                    *reason = "property count declared:" + std::to_string(declared.properties.size()) + " actual:" + std::to_string(actual_properties.size());
                }
                return false;
            }
            std::map<std::string, const PropertyMetadata*> actual_property_by_key;
            for(const auto& property : actual_properties){
                actual_property_by_key[property.key] = &property;
            }
            for(const auto& declared_property : declared.properties){
                const auto it = actual_property_by_key.find(declared_property.key);
                if(it == actual_property_by_key.end()){
                    if(reason != nullptr){
                        *reason = "declared property:" + declared_property.key + " is not declared by tool instance";
                    }
                    return false;
                }
                if(!PropertyMetadataMatches(declared_property, *it->second, reason)){
                    return false;
                }
            }
            return true;
        }
    }

    ToolFactory::ToolFactory()
    {
    }

    ToolFactory::~ToolFactory()
    {
        unloadAll();
    }

    bool ToolFactory::registerCreator(const std::string& clsid, CreatorFunc creator)
    {
        if(clsid.empty() || !creator){
            AGV_LOG_ERROR("Invalid tool creator for clsid:{}", clsid);
            return false;
        }
        std::lock_guard lk(mutex_);
        for(const auto& kv : loader_dict_){
            if(kv.second.cls_iid == clsid){
                AGV_LOG_ERROR("Tool clsid:{} is already loaded from plugin file:{}", clsid, kv.first.string());
                return false;
            }
        }
        registered_creators_[clsid] = std::move(creator);
        return true;
    }

    bool ToolFactory::registerMetadata(const std::string& clsid, ToolMetadata meta)
    {
        std::lock_guard lk(mutex_);
        if(clsid.empty()){
            AGV_LOG_ERROR("Empty clsid for tool metadata");
            return false;
        }
        if(meta.clsid.empty()){
            meta.clsid = clsid;
        }else if(meta.clsid != clsid){
            AGV_LOG_ERROR("Metadata clsid:{} mismatches registration key:{}", meta.clsid, clsid);
            return false;
        }
        if(meta.abi_version == kToolAbiV1){
            meta.abi_version = kToolAbiCurrent;
        }
        registered_metadata_[clsid] = std::move(meta);
        return true;
    }

    bool ToolFactory::getToolMeta(const std::string& clsid, ToolMetadata* out) const
    {
        if(out == nullptr){
            return false;
        }
        {
            std::lock_guard lk(mutex_);
            const auto explicit_meta = registered_metadata_.find(clsid);
            if(explicit_meta != registered_metadata_.end()){
                *out = explicit_meta->second;
                return true;
            }
            for(const auto& kv : loader_dict_){
                if(kv.second.cls_iid == clsid && kv.second.abi_version >= kToolAbiV2 && kv.second.has_metadata){
                    *out = kv.second.metadata;
                    return true;
                }
            }
        }
        // 无显式元数据时创建临时实例反射 Pin 清单；探针 iid 不参与运行。
        auto probe = createTool(clsid, "__meta_probe__");
        if(probe == nullptr){
            return false;
        }
        ToolMetadata meta;
        meta.abi_version = kToolAbiCurrent;
        meta.clsid = clsid;
        meta.name = probe->nameCopy();
        meta.pins = probe->pinMetadata();
        meta.properties = probe->propertyMetadata();
        *out = std::move(meta);
        return true;
    }

    std::vector<ToolMetadata> ToolFactory::getAllToolMetas() const
    {
        std::vector<std::string> clsids;
        {
            std::lock_guard lk(mutex_);
            for(const auto& kv : registered_creators_){
                clsids.push_back(kv.first);
            }
            for(const auto& kv : registered_metadata_){
                if(std::find(clsids.begin(), clsids.end(), kv.first) == clsids.end()){
                    clsids.push_back(kv.first);
                }
            }
            for(const auto& kv : loader_dict_){
                if(std::find(clsids.begin(), clsids.end(), kv.second.cls_iid) == clsids.end()){
                    clsids.push_back(kv.second.cls_iid);
                }
            }
        }
        std::vector<ToolMetadata> result;
        result.reserve(clsids.size());
        for(const auto& clsid : clsids){
            ToolMetadata meta;
            if(getToolMeta(clsid, &meta)){
                result.push_back(std::move(meta));
            }
        }
        return result;
    }

    int ToolFactory::getToolAbiVersion(const std::string& clsid) const
    {
        std::lock_guard lk(mutex_);
        if(registered_creators_.contains(clsid) || registered_metadata_.contains(clsid)){
            return kToolAbiCurrent;
        }
        for(const auto& kv : loader_dict_){
            if(kv.second.cls_iid == clsid){
                return kv.second.abi_version;
            }
        }
        return 0;
    }

    int ToolFactory::getToolLayoutVersion(const std::string &clsid) const
    {
        std::lock_guard lk(mutex_);
        for(const auto& kv : loader_dict_){
            if(kv.second.cls_iid == clsid){
                return kv.second.layout_version;
            }
        }
        return 0;
    }

    bool ToolFactory::loadToolFile(const path& filepath)
    {
        try{
            return loadToolFileImpl(filepath);
        }catch(const std::exception& e){
            AGV_LOG_ERROR("Loading tool file:{} failed with exception: {}", filepath.string(), e.what());
            return false;
        }catch(...){
            AGV_LOG_ERROR("Loading tool file:{} failed with unknown exception", filepath.string());
            return false;
        }
    }

    bool ToolFactory::loadToolFileImpl(const path& filepath)
    {
        {
            std::lock_guard lk(mutex_);
            if(loader_dict_.contains(filepath)){
                AGV_LOG_WARN("The tool file:{} already loaded!", filepath.string());
                return true;
            }
        }
        // 在 DLL 尚未卸载时捕获入口异常：异常对象/类型信息可能依赖插件映像，不能让外层 catch
        // 在 loadToolFileImpl 展开、di.loader 卸载 DLL 之后才处理。
        const auto call_plugin = [&filepath](auto&& fn, const char* what) -> decltype(fn()){
            using Result = decltype(fn());
            try{
                return fn();
            }catch(const std::exception& e){
                AGV_LOG_ERROR("Plugin call {} threw while loading file:{}: {}", what, filepath.string(), e.what());
                return Result{};
            }catch(...){
                AGV_LOG_ERROR("Plugin call {} threw unknown exception while loading file:{}", what, filepath.string());
                return Result{};
            }
        };

        auto loader = std::make_unique<DynamicLibraryLoader>();
        if(!loader->load(filepath.string())){
            AGV_LOG_ERROR("Load tool file:{} failed!", filepath.string());
            return false;
        }
        DllInfo di;
        di.get_tool_clsid_func = loader->getFunction<GetToolClsIdFunc>("GetToolClsID");
        di.create_tool_func  = loader->getFunction<CreateToolInstanceFunc>("CreateToolInstance");
        di.destroy_tool_func = loader->getFunction<DestroyToolInstanceFunc>("DestroyToolInstance");
        auto get_abi_version = loader->getFunction<GetToolAbiVersionFunc>("GetToolABIVersion");
        auto get_meta = loader->getFunction<GetToolMetaFunc>("GetToolMeta");
        auto get_layout_version = loader->getFunction<GetToolLayoutVersionFunc>("GetToolLayoutVersion");
        di.loader = std::move(loader);
        if(!di){
            AGV_LOG_ERROR("Invalid tool file:{} failed!", filepath.string());
            return false;
        }
        const char* cls_iid = call_plugin([&di]{ return (di.get_tool_clsid_func)(); }, "GetToolClsID");
        if(cls_iid == nullptr || cls_iid[0] == '\0'){
            AGV_LOG_ERROR("Tool file:{} exports empty cls id", filepath.string());
            return false;
        }
        di.cls_iid = cls_iid;
        // 类布局无法跨版本兼容：要求插件显式声明并与宿主精确匹配。
        // 缺少该符号说明插件按旧 SDK 编译，直接拒绝，而不是等第一次虚函数调用时崩溃。
        if(get_layout_version == nullptr){
            AGV_LOG_ERROR("Tool file:{} doesn't export GetToolLayoutVersion, rebuild it against current SDK", filepath.string());
            return false;
        }
        di.layout_version = call_plugin([&]{ return get_layout_version(); }, "GetToolLayoutVersion");
        if(di.layout_version != kToolLayoutVersion){
            AGV_LOG_ERROR("Tool layout version:{} mismatches host:{}, file:{}", di.layout_version, kToolLayoutVersion, filepath.string());
            return false;
        }
        // 元数据格式版本可缺省（按 v1 解析），但布局版本必须导出。
        if(get_abi_version != nullptr){
            di.abi_version = static_cast<int>(call_plugin([&]{ return get_abi_version(); }, "GetToolABIVersion"));
            if(!IsToolAbiVersionSupported(di.abi_version)){
                AGV_LOG_ERROR("Unsupported tool ABI version:{} in file:{}", di.abi_version, filepath.string());
                return false;
            }
        }
        if(di.abi_version >= kToolAbiV2){
            const auto* c_meta = get_meta != nullptr ? call_plugin([&]{ return get_meta(); }, "GetToolMeta") : nullptr;
            if(c_meta != nullptr){
                if(!CopyToolMetadata(c_meta, &di.metadata) || di.metadata.clsid != di.cls_iid){
                    AGV_LOG_ERROR("Invalid tool metadata in file:{}", filepath.string());
                    return false;
                }
                if(di.metadata.abi_version != di.abi_version){
                    AGV_LOG_ERROR("Tool metadata ABI:{} mismatches declared ABI:{}", di.metadata.abi_version, di.abi_version);
                    return false;
                }
                di.has_metadata = true;
            }
            // 无论是否提供静态元数据都要探针：有静态元数据时校验一致；没有时由探针反射构建元数据。
            ToolPtr probe_raw = call_plugin([&di]{ return (di.create_tool_func)(""); }, "CreateToolInstance");
            if(probe_raw == nullptr){
                AGV_LOG_ERROR("Failed to create probe instance for tool:{} in file:{}", di.cls_iid, filepath.string());
                return false;
            }
            ToolUPtr probe(probe_raw, ToolDeleter{di.destroy_tool_func, di.loader});
            probe->sealPinLayout();
            if(di.has_metadata){
                std::string mismatch;
                if(!ToolMetadataMatches(di.metadata, *probe, &mismatch)){
                    AGV_LOG_ERROR("Tool metadata mismatch for file:{}: {}", filepath.string(), mismatch);
                    return false;
                }
            }else{
                // GetToolMeta 可省略：以探针实例的构造期声明作为唯一元数据来源，避免插件双写漂移。
                di.metadata.abi_version = di.abi_version;
                di.metadata.clsid = di.cls_iid;
                di.metadata.name = probe->nameCopy();
                di.metadata.pins = probe->pinMetadata();
                di.metadata.properties = probe->propertyMetadata();
                di.has_metadata = true;
            }
        }
        // 加载/探针构造都在锁外完成；插入前重新做 clsid/文件冲突检查。
        std::lock_guard lk(mutex_);
        if(loader_dict_.contains(filepath)){
            AGV_LOG_WARN("The tool file:{} was loaded concurrently", filepath.string());
            return true;
        }
        for(const auto& kv : loader_dict_){
            if(kv.second.cls_iid == di.cls_iid){
                AGV_LOG_ERROR("Tool clsid:{} is already loaded from file:{}", di.cls_iid, kv.first.string());
                return false;
            }
        }
        if(registered_creators_.contains(di.cls_iid)){
            AGV_LOG_ERROR("Tool clsid:{} is already registered in-process, plugin file:{} rejected", di.cls_iid, filepath.string());
            return false;
        }
        loader_dict_[filepath] = std::move(di);
        return true;
    }

    ToolUPtr ToolFactory::createTool(const std::string& clsid, const std::string& iid) const
    {
        try{
            return createToolImpl(clsid, iid);
        }catch(const std::exception& e){
            AGV_LOG_ERROR("Creating tool:{} failed with exception: {}", clsid, e.what());
            return nullptr;
        }catch(...){
            AGV_LOG_ERROR("Creating tool:{} failed with unknown exception", clsid);
            return nullptr;
        }
    }

    ToolUPtr ToolFactory::createToolImpl(const std::string& clsid, const std::string& iid) const
    {
        CreatorFunc creator;
        CreateToolInstanceFunc create_func = nullptr;
        DestroyToolInstanceFunc destroy_func = nullptr;
        DllLoaderPtr loader;
        bool registered = false;
        {
            std::lock_guard lk(mutex_);
            const auto it = registered_creators_.find(clsid);
            if(it != registered_creators_.end()){
                creator = it->second;
                registered = true;
            }else{
                for(const auto& kv : loader_dict_){
                    if(kv.second.cls_iid == clsid){
                        create_func = kv.second.create_tool_func;
                        destroy_func = kv.second.destroy_tool_func;
                        loader = kv.second.loader;
                        break;
                    }
                }
            }
        }
        if(registered){
            auto tool = creator ? creator(iid) : nullptr;
            if(tool == nullptr){
                AGV_LOG_ERROR("Registered creator of clsid:{} returned null!", clsid);
                return nullptr;
            }
            // 构造期声明结束：之后不允许再改 Pin 布局。
            tool->sealPinLayout();
            if(tool->getClsGuid() != clsid){
                AGV_LOG_ERROR("Creator clsid:{} returned tool with mismatched clsid:{}", clsid, tool->getClsGuid());
                return nullptr;
            }
            return tool;
        }
        if(create_func == nullptr){
            return nullptr;
        }
        ToolPtr new_instance = create_func(iid.c_str());
        if(new_instance == nullptr){
            AGV_LOG_ERROR("Create tool instance of clsid:{} failed!", clsid);
            return nullptr;
        }
        ToolUPtr new_tool(new_instance, ToolDeleter{destroy_func, loader});
        new_tool->sealPinLayout();
        if(new_tool->getClsGuid() != clsid){
            AGV_LOG_ERROR("Plugin clsid:{} returned tool with mismatched clsid:{}", clsid, new_tool->getClsGuid());
            return nullptr;
        }
        return new_tool;
    }

    void ToolFactory::unloadToolFile(const path& filepath)
    {
        std::lock_guard lk(mutex_);
        for(auto& kv : loader_dict_){
            if(kv.first == filepath){
                auto& di = kv.second;
                di.loader = nullptr;
                loader_dict_.erase(filepath);
                break;
            }
        }
    }

    void ToolFactory::unloadAll()
    {
        std::lock_guard lk(mutex_);
        for(auto& kv : loader_dict_){
            auto& di = kv.second;
            di.loader = nullptr;
        }
        loader_dict_.clear();
    }

}