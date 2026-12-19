/* 
 *   AgileVison is a generic vision framework, which provides some functional modules
 *   to make you more easier to fast construct your project vison solution implementation.
 *  
 *   File: image_source_tool.cpp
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
#include "image_source_tool.h"
#include <algorithm>
#include <QCollator>
#include <QDir>
#include <QFileInfo>
#include <QStringList>
#include "agile_vision/basic/log_service.h"
#include "agile_vision/core/execution_scope.h"

namespace agv::toolbox::image_source {

    using namespace agv::core;

    namespace
    {
        std::vector<std::string> ScanImages(const std::string& folder, const std::string& format)
        {
            std::vector<std::string> result;
            if(folder.empty()){
                return result;
            }
            QDir dir(QString::fromStdString(folder));
            if(!dir.exists()){
                return result;
            }
            QStringList patterns;
            for(const QString& part : QString::fromStdString(format).split(';', Qt::SkipEmptyParts)){
                const QString trimmed = part.trimmed();
                if(!trimmed.isEmpty()){
                    patterns.append(trimmed);
                }
            }
            if(patterns.isEmpty()){
                patterns.append(QStringLiteral("*.png"));
            }
            const QFileInfoList entries = dir.entryInfoList(patterns, QDir::Files, QDir::NoSort);
            QStringList paths;
            paths.reserve(entries.size());
            for(const QFileInfo& info : entries){
                paths.append(info.absoluteFilePath());
            }
            // 自然排序：img_2 排在 img_10 之前，保证「当前序号」符合直觉。
            QCollator collator;
            collator.setNumericMode(true);
            collator.setCaseSensitivity(Qt::CaseInsensitive);
            std::sort(paths.begin(), paths.end(), [&collator](const QString& lhs, const QString& rhs){
                return collator.compare(lhs, rhs) < 0;
            });
            result.reserve(static_cast<size_t>(paths.size()));
            for(const QString& path : paths){
                result.push_back(path.toStdString());
            }
            return result;
        }
    }

    ImageSourceTool::ImageSourceTool(const std::string& iid)
        : Tool(iid)
    {
        declareSourcePins({
            {kImage, DataSpec::SingleImage(), "Image"},
            {kTotalCount, DataSpec::SingleInt(), "Total count"},
            {kCurrentFileName, DataSpec::SingleString(), "Current file name"},
            {kCurrentIndex, DataSpec::SingleInt(), "Current index"},
        });
        // subtype 作为 UI 编辑器提示：1=文件夹选择、2=后缀多选（由宿主属性面板解释）。
        DataSpec folder_spec = DataSpec::SingleString();
        folder_spec.subtype = 1;
        declareProperty(kFolder, folder_spec, "Image folder", String());
        DataSpec format_spec = DataSpec::SingleString();
        format_spec.subtype = 2;
        declareProperty(kFormat, format_spec, "File format", String("*.png;*.jpg;*.jpeg;*.bmp"));
        // 画布布局：与 StudioTool 保持一致，便于宿主在画布上定位节点。
        declareProperty("ui.x", DataSpec::SingleInt(), "Canvas X", 0);
        declareProperty("ui.y", DataSpec::SingleInt(), "Canvas Y", 0);
        declareProperty("ui.title", DataSpec::SingleString(), "Canvas Title", String());
    }

    ImageSourceTool::~ImageSourceTool()
    {
    }

    std::string ImageSourceTool::getClsGuid() const
    {
        return kClsId;
    }

    bool ImageSourceTool::requestOutputData(agv::core::ExecutionScope& scope)
    {
        if(scope.isCancelled()){
            return false;
        }
        std::lock_guard<std::mutex> lk(mutex_);
        const std::string folder = propertyString(kFolder).value_or(String());
        const std::string format = propertyString(kFormat).value_or(String("*.png"));
        if(folder != last_folder_ || format != last_format_){
            image_files_ = ScanImages(folder, format);
            last_folder_ = folder;
            last_format_ = format;
            cursor_ = 0;
        }
        if(image_files_.empty()){
            AGV_LOG_ERROR("Image source tool:{} has no image in folder:{}", name(), folder);
            return false;
        }
        const size_t index = cursor_ % image_files_.size();
        const std::string& file = image_files_[index];
        QImage loaded(QString::fromStdString(file));
        if(loaded.isNull()){
            AGV_LOG_ERROR("Image source tool:{} failed to load:{}", name(), file);
            return false;
        }
        auto frame_image = std::make_shared<QImage>(loaded.convertToFormat(QImage::Format_RGB888));
        if(frame_image->isNull()){
            AGV_LOG_ERROR("Image source tool:{} failed to convert:{}", name(), file);
            return false;
        }
        agv::ImageData image{};
        image.width = static_cast<uint32_t>(frame_image->width());
        image.height = static_cast<uint32_t>(frame_image->height());
        image.pixel_format = static_cast<uint16_t>(agv::PixelFormat::kRGB888);
        image.plane_count = 1;
        image.planes[0] = agv::ImagePlane{frame_image->bits(),
            static_cast<uint32_t>(frame_image->bytesPerLine()),
            static_cast<uint32_t>(frame_image->sizeInBytes())};

        auto* image_pin = getSourcePin(kImage);
        auto* total_pin = getSourcePin(kTotalCount);
        auto* name_pin = getSourcePin(kCurrentFileName);
        auto* index_pin = getSourcePin(kCurrentIndex);
        if(image_pin == nullptr || total_pin == nullptr || name_pin == nullptr || index_pin == nullptr){
            AGV_LOG_ERROR("Image source tool:{} lost output pins", name());
            return false;
        }
        const std::string file_name = QFileInfo(QString::fromStdString(file)).fileName().toStdString();
        image_pin->mutableDataBuffer().setImageValue(agv::ImageHandle(image, frame_image));
        total_pin->mutableDataBuffer().setIntValue(static_cast<int>(image_files_.size()));
        name_pin->mutableDataBuffer().setStringValue(file_name.c_str());
        index_pin->mutableDataBuffer().setIntValue(static_cast<int>(index));
        cursor_ = (index + 1) % image_files_.size();
        return true;
    }

    void ImageSourceTool::setFolder(const std::string& value)
    {
        setPropertyString(kFolder, value);
    }

    std::string ImageSourceTool::folder() const
    {
        return propertyString(kFolder).value_or(std::string());
    }

    void ImageSourceTool::setFormat(const std::string& value)
    {
        setPropertyString(kFormat, value);
    }

    std::string ImageSourceTool::format() const
    {
        return propertyString(kFormat).value_or(std::string());
    }

    ImageSourceToolInterface* AsImageSourceToolInterface(agv::core::Tool* tool)
    {
        return dynamic_cast<ImageSourceToolInterface*>(tool);
    }

}
