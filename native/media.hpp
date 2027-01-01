#pragma once

using MediaInfo = QList<QPair<QString, QString>>;

inline QString pixelSize(QSize size) {
    return QString("%1 × %2 px").arg(size.width()).arg(size.height());
}

// QLabel caches its preferred size, but a selectable label otherwise lays
// out its document again at each new width while dragging the splitter.
struct InspectorText : QLabel {
    using QLabel::QLabel;
    int heightForWidth(int width) const override {
        const auto hint = sizeHint();
        if (width > hint.width() && hint.height() == fontMetrics().height())
            return hint.height();
        return QLabel::heightForWidth(width);
    }
};

// Keep metadata selectable and plain text, including camera-supplied strings.
struct MediaFields : QWidget {
    QGridLayout *grid = new QGridLayout(this);
    MediaInfo values;
    MediaFields() {
        grid->setContentsMargins(0, 0, 0, 0);
        grid->setHorizontalSpacing(16);
        grid->setVerticalSpacing(5);
        grid->setColumnStretch(1, 1);
        hide();
    }
    void present(const MediaInfo &info) {
        if (values == info)
            return;
        values = info;
        while (auto item = grid->takeAt(0)) {
            delete item->widget();
            delete item;
        }
        for (const auto &[name, text] : info) {
            if (text.isEmpty())
                continue;
            int n = grid->count() / 2;
            auto value = label<InspectorText>(text.simplified().left(160));
            value->setTextInteractionFlags(Qt::TextSelectableByMouse);
            value->setWordWrap(true);
            value->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
            grid->addWidget(label(name, "meta"), n, 0, Qt::AlignTop);
            grid->addWidget(value, n, 1);
        }
        setVisible(grid->count() > 0);
    }
};

struct ImagePreview {
    QImage image;
    MediaInfo info;
    static ImagePreview read(const QString &path, bool decode) {
        QImageReader reader(path);
        reader.setAutoTransform(true);
        auto size = reader.size();
        const auto transform = reader.transformation();
        ImagePreview result;
        if (decode) {
            if (size.isValid() && (size.width() > 1024 || size.height() > 1024))
                reader.setScaledSize(size.scaled(1024, 1024, Qt::KeepAspectRatio));
            result.image = reader.read();
        }
        if (transform.testFlag(QImageIOHandler::TransformationRotate90))
            size.transpose();
        if (!size.isValid())
            size = result.image.size();
        if (size.isEmpty())
            return result;
        result.info.append({"Dimensions", pixelSize(size)});
        const double pixels = double(size.width()) * size.height();
        if (pixels >= 100000)
            result.info.append({"Resolution", QString::number(pixels / 1e6, 'f', 1) + " MP"});
        if (!result.image.isNull()) {
            const auto &image = result.image;
            const auto model = image.pixelFormat().colorModel();
            if (model == QPixelFormat::Grayscale)
                result.info.emplaceBack("Color model", "Grayscale");
            else if (model == QPixelFormat::RGB || model == QPixelFormat::BGR)
                result.info.emplaceBack("Color model", "RGB");
            else if (model == QPixelFormat::CMYK)
                result.info.emplaceBack("Color model", "CMYK");
            if (!image.colorSpace().description().isEmpty())
                result.info.append({"Color space", image.colorSpace().description()});
            if (image.hasAlphaChannel())
                result.info.emplaceBack("Alpha channel", "Yes");
        }
        return result;
    }
};

// ExifTool is optional. Only request specific photo fields, never embedded
// thumbnails or location data. Basic image properties come from Qt alone.
inline MediaInfo photoInfo(QByteArray data) {
    const auto rows = QJsonDocument::fromJson(data).array();
    if (rows.isEmpty())
        return {};
    const auto object = rows.first().toObject();
    const auto get = [&](const char *key) {
        return object.value(key).toVariant().toString().simplified().left(160);
    };
    const auto make = get("Make"), model = get("Model");
    const auto camera =
        model.startsWith(make, Qt::CaseInsensitive) ? model : (make + " " + model).trimmed();
    QStringList exposure;
    if (!get("FNumber").isEmpty())
        exposure << "ƒ/" + get("FNumber");
    if (!get("ExposureTime").isEmpty())
        exposure << get("ExposureTime") + " s";
    if (!get("ISO").isEmpty())
        exposure << "ISO " + get("ISO");
    MediaInfo info;
    auto add = [&](QString key, QString value) {
        if (!value.isEmpty())
            info.append({key, value});
    };
    add("Taken", get("DateTimeOriginal"));
    add("Camera", camera);
    add("Lens", get("LensModel"));
    add("Focal length", get("FocalLength"));
    add("Exposure", exposure.join(" · "));
    return info;
}
