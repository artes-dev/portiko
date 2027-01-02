// Window's inspector. Workers only publish results for the current selection.
QLabel *fileName = nullptr, *typeValue = nullptr, *sizeValue = nullptr, *modifiedValue = nullptr,
       *createdValue = nullptr, *pageCount = nullptr;
QWidget *propertiesBox = nullptr, *pageControls = nullptr, *tagBar = nullptr;
QScrollArea *inspectionScroll = nullptr;
Paper *paper = nullptr;
MediaPreview *playback = nullptr;
MediaFields *mediaFields = nullptr;
QProcess *photoWorker = nullptr;
void stopPlayback() {
    delete std::exchange(playback, nullptr);
}

QPushButton *where, *previousPage, *nextPage, *editTags;
QHBoxLayout *chips;
QProcess *pdfWorker = nullptr;
QString inspectedFile;
QStringList tags;
int pageIndex = 0, pageTotal = 0;
void showInspector(bool visible) {
    if (visible && !preview)
        setupInspector();
    if (!visible) {
        stopPlayback();
        if (paper)
            paper->release();
    }
    pane->setVisible(visible);
    peek->setChecked(visible);
    adaptPlaces();
}
void setupInspector() {
    pic = label("");
    details = label("");
    fileName = label<InspectorText>("", "fieldTitle");
    typeValue = label("");
    sizeValue = label("");
    modifiedValue = label("");
    createdValue = label("");
    pageCount = label("");
    propertiesBox = new QWidget;
    pageControls = new QWidget;
    tagBar = new QWidget;
    inspectionScroll = new QScrollArea;
    paper = new Paper;
    preview = new DocumentView;
    auto inspector = column(pane);
    inspector->setSpacing(0);
    auto caption = row(nullptr, 12);
    caption->setContentsMargins(16, 3, 10, 3);
    inspector->addLayout(caption);
    caption->addWidget(label("Inspector", "previewTitle"));
    caption->addStretch();
    caption->addWidget(button("close", "", "Close inspector  F11", [this] { togglePane(); }));
    inspector->addWidget(inspectionScroll, 1);
    inspectionScroll->setFrameShape(QFrame::NoFrame);
    inspectionScroll->setWidgetResizable(true);
    inspectionScroll->setHorizontalScrollBarPolicy(Qt::ScrollBarAlwaysOff);
    inspectionScroll->setFocusPolicy(Qt::NoFocus);
    auto body = new QWidget;
    body->setObjectName("inspectorBody");
    inspectionScroll->setWidget(body);
    auto stack = column(body);
    stack->setContentsMargins(12, 2, 12, 14);
    stack->setSpacing(6);
    details->setWordWrap(true);
    details->setAlignment(Qt::AlignCenter);
    details->setObjectName("meta");
    stack->addWidget(details, 1);
    stack->addWidget(preview, 1);
    preview->setMinimumHeight(157);
    preview->setTheme(lightTheme);
    preview->wordWrap->setChecked(prefs.value("inspectorWordWrap", true).toBool());
    connect(preview->wordWrap, &QCheckBox::toggled, this,
            [this](bool wrap) { prefs.setValue("inspectorWordWrap", wrap); });
    stack->addWidget(paper, 1);
    stack->addWidget(pageControls);
    auto paging = row(pageControls);
    paging->addStretch();
    previousPage = button("back", "", "Previous page", [this] { renderPage(pageIndex - 1); });
    nextPage = button("next", "", "Next page", [this] { renderPage(pageIndex + 1); });
    pageCount->setAlignment(Qt::AlignCenter);
    pageCount->setMinimumWidth(76);
    paging->addWidget(previousPage);
    paging->addWidget(pageCount);
    paging->addWidget(nextPage);
    paging->addStretch();
    stack->addWidget(propertiesBox);
    propertiesBox->setObjectName("propertiesBox");
    tagBar->setObjectName("tagBar");
    pageControls->setObjectName("mediaControls");
    auto box = column(propertiesBox);
    box->setContentsMargins(5, 3, 5, 0);
    box->setSpacing(8);
    auto title = row();
    title->addWidget(pic);
    fileName->setTextInteractionFlags(Qt::TextSelectableByMouse);
    fileName->setWordWrap(true);
    fileName->setMinimumWidth(0);
    fileName->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
    title->addWidget(fileName, 1);
    box->addLayout(title);
    auto actions = row();
    actions->addWidget(button("external", "Open", "Open selected item", [this] {
        if (auto index = inspectedIndex(); index.isValid())
            open(index);
    }));
    actions->addSpacing(7);
    actions->addWidget(button("copy", "Copy Path", "Copy full path", [this] {
        if (inspectedIndex().isValid()) {
            QApplication::clipboard()->setText(publicLocation(inspectedFile));
            say("Path copied");
        }
    }));
    actions->addStretch();
    box->addLayout(actions);
    box->addWidget(divider());
    auto fields = new QGridLayout;
    fields->setHorizontalSpacing(16);
    fields->setVerticalSpacing(5);
    fields->setColumnStretch(1, 1);
    auto field = [&](QString title, QWidget *value) {
        int n = fields->count() / 2;
        fields->addWidget(label(title, "meta"), n, 0);
        fields->addWidget(value, n, 1);
        value->setMinimumWidth(0);
        value->setSizePolicy(QSizePolicy::Ignored, QSizePolicy::Preferred);
        if (auto l = qobject_cast<QLabel *>(value))
            l->setTextInteractionFlags(Qt::TextSelectableByMouse);
    };
    field("Type", typeValue);
    field("Size", sizeValue);
    field("Modified", modifiedValue);
    field("Created", createdValue);
    where = button(
        "", "", "Show containing folder",
        [this] {
            if (inspectedIndex().isValid()) {
                const auto dir = QFileInfo(inspectedFile).absolutePath();
                if (dir == path && search.isEmpty()) {
                    active()->scrollTo(inspectedIndex());
                    active()->setFocus();
                } else {
                    const auto name = QFileInfo(inspectedFile).fileName();
                    navigate(dir);
                    revealAfterNavigation(name);
                }
            }
        },
        "where");
    where->setStyleSheet("QPushButton {text-align: left; padding-left: 0; color: palette(link);}");
    field("Location", where);
    box->addLayout(fields);
    mediaFields = new MediaFields;
    box->addWidget(mediaFields);
    box->addWidget(divider());
    auto tagRow = row(tagBar);
    tagRow->addWidget(label("Tags", "meta"));
    chips = row();
    tagRow->addLayout(chips);
    editTags = button("plus", "", "Edit tags", [this] { tagDialog(); });
    tagRow->addWidget(editTags);
    tagRow->addStretch();
    box->addWidget(tagBar);
    propertiesBox->hide();
    pageControls->hide();
    paper->hide();
}
Entry inspectedEntry(const QModelIndex &idx) const {
    if (showingRecent())
        return RecentTree::entry(recent->file(idx));
    return files.rows.at(sorted.mapToSource(idx).row());
}
QModelIndex inspectedIndex() {
    if (showingNetwork())
        return {};
    auto selected = active()->selectionModel()->selectedRows();
    if (selected.size() != 1 || QDir(path).filePath(inspectedEntry(selected.front()).name.toString()) != inspectedFile)
        return {};
    return selected.front();
}
void drawTags() {
    clearLayout(chips);
    if (tags.isEmpty())
        return;
    auto title = fontMetrics().elidedText(tags.first(), Qt::ElideMiddle, 84);
    if (tags.size() > 1)
        title += QString("  +%1").arg(tags.size() - 1);
    chips->addWidget(button("tag", title, tags.join(", "), [this] { tagDialog(); }, "chip", accent));
}
void loadTags(int id) {
    auto file = QFile::encodeName(inspectedFile);
    auto read = new QFutureWatcher<QByteArray>(this);
    connect(read, &QFutureWatcherBase::finished, this, [this, read, id] {
        read->deleteLater();
        if (id != previewId)
            return;
        auto data = read->result();
        if (data.isNull()) {
            editTags->setEnabled(false);
            editTags->setToolTip("File tags unavailable on this filesystem");
            return;
        }
        tags = QString::fromUtf8(data).split(',', Qt::SkipEmptyParts);
        editTags->setEnabled(true);
        drawTags();
    });
    read->setFuture(QtConcurrent::run([file]() -> QByteArray {
        QByteArray buffer(65536, Qt::Uninitialized);
        auto n = ::lgetxattr(file.constData(), "user.xdg.tags", buffer.data(), buffer.size());
        if (n < 0)
            return errno == ENODATA ? QByteArray("") : QByteArray();
        buffer.resize(n);
        return buffer;
    }));
}
void tagDialog() {
    if (!inspectedIndex().isValid() || !editTags->isEnabled())
        return;
    bool ok = false;
    const auto id = previewId;
    auto text = QInputDialog::getText(this, "Edit tags",
                                      "Separate tags with commas. Clear the field to remove all tags.",
                                      QLineEdit::Normal, tags.join(", "), &ok);
    if (!ok || id != previewId || !inspectedIndex().isValid())
        return;
    QStringList next;
    for (auto item : text.split(',')) {
        item = item.trimmed();
        if (!item.isEmpty() && !next.contains(item))
            next << item;
    }
    if (next == tags)
        return;
    const auto file = QFile::encodeName(inspectedFile);
    const auto data = next.join(',').toUtf8();
    editTags->setEnabled(false);
    auto save = new QFutureWatcher<int>(this);
    connect(save, &QFutureWatcherBase::finished, this, [=, this] {
        save->deleteLater();
        if (save->result())
            problem("Could not save file tags. " + QString::fromLocal8Bit(strerror(save->result())));
        if (id != previewId)
            return;
        editTags->setEnabled(true);
        if (!save->result()) {
            tags = next;
            drawTags();
        }
    });
    save->setFuture(QtConcurrent::run([file, data]() {
        const int rc = data.isEmpty() ? ::lremovexattr(file.constData(), "user.xdg.tags")
                                      : ::lsetxattr(file.constData(), "user.xdg.tags", data.constData(),
                                                    data.size(), 0);
        return rc ? errno : 0;
    }));
}

void pdfJob(QString command, QStringList args, Reply success) {
    cancel(pdfWorker);
    const int id = previewId;
    const auto failed = [this, id](QString) {
        pdfWorker = nullptr;
        if (id != previewId)
            return;
        paper->hide();
        details->setText("PDF preview unavailable. Check the document or install Poppler tools.");
        details->show();
    };
    pdfWorker = job(
        args, {},
        [this, success, id](QByteArray data) {
            pdfWorker = nullptr;
            if (id == previewId)
                success(data);
        },
        failed, command);
    QTimer::singleShot(8000, pdfWorker, [worker = pdfWorker] { worker->kill(); });
}
void renderPage(int page) {
    if (page < 1 || page > pageTotal || !inspectedIndex().isValid())
        return;
    pageIndex = page;
    previousPage->setEnabled(page > 1);
    nextPage->setEnabled(page < pageTotal);
    pageCount->setText(QString("%1  /  %2").arg(page).arg(pageTotal));
    pageControls->show();
    paper->hide();
    details->setText("Rendering page…");
    details->show();
    pdfJob("pdftoppm",
           {"-q", "-f", QString::number(page), "-singlefile", "-scale-to", "1024", "-png", inspectedFile},
           [this](QByteArray data) {
               auto image = QImage::fromData(data, "PNG");
               if (image.isNull()) {
                   details->setText("Could not render this page.");
                   return;
               }
               details->hide();
               paper->present(image, true);
           });
}
void inspectImage(int id, bool decode) {
    details->setText(decode ? "Loading image…" : "Image exceeds the preview limit");
    auto worker = new QFutureWatcher<ImagePreview>(this);
    connect(worker, &QFutureWatcherBase::finished, this, [this, worker, id, decode] {
        worker->deleteLater();
        if (id != previewId)
            return;
        const auto result = worker->result();
        mediaFields->present(result.info);
        if (!result.image.isNull()) {
            details->hide();
            paper->present(result.image, false);
        } else if (decode)
            details->setText("Cannot preview this image.");

        const auto ext = QFileInfo(inspectedFile).suffix().toLower();
        if (!decode ||
            !QStringList{"jpg", "jpeg", "heif", "heic", "webp", "avif", "tif", "tiff", "png"}.contains(ext))
            return;
        auto exif = QStandardPaths::findExecutable("exiftool");
        if (exif.isEmpty())
            return;
        photoWorker = job(
            {"-config", "", "-fast2", "-q", "-q", "-j", "-s", "-d", "%Y-%m-%d %H:%M:%S",
             "-DateTimeOriginal", "-Make", "-Model", "-LensModel", "-FNumber", "-ExposureTime", "-ISO",
             "-FocalLength", inspectedFile},
            {},
            [this, id](QByteArray data) {
                photoWorker = nullptr;
                if (id == previewId)
                    mediaFields->present(mediaFields->values + photoInfo(data));
            },
            [this](QString) { photoWorker = nullptr; }, exif);
        QTimer::singleShot(4000, photoWorker, [worker = photoWorker] { worker->kill(); });
    });
    worker->setFuture(QtConcurrent::run(ImagePreview::read, inspectedFile, decode));
}

void inspect() {
    int id = ++previewId;
    cancel(pdfWorker);
    cancel(photoWorker);
    if (!preview)
        return;
    if (playback && !pane->isHidden()) {
        const auto index = inspectedIndex();
        if (index.isValid()) {
            const auto item = inspectedEntry(index);
            if (!playback->failed && item.kind == 0 && item.size == playback->bytes &&
                item.modified == playback->modified)
                return; // A directory refresh should not restart the same file.
        }
    }
    stopPlayback();
    mediaFields->present({});
    const QString previousFile = inspectedFile;
    const int previousPageIndex = pageIndex;
    preview->clear();
    pageControls->hide();
    pageTotal = pageIndex = 0;
    propertiesBox->hide();
    paper->hide();
    paper->release();
    paper->image = {};
    inspectedFile.clear();
    tags.clear();
    drawTags();
    if (pane->isHidden())
        return;
    inspectionScroll->verticalScrollBar()->setValue(0);
    auto ids = active()->selectionModel()->selectedRows();
    details->show();
    if (showingNetwork()) {
        const auto url = network->selected();
        const auto local = mountPath(url);
        QString text = Locations::isUrl(url) ? QUrl(url).toDisplayString() : url;
        if (url.isEmpty())
            text = "Select a network location";
        else if (network->discovery && network->discovery->failed.contains(url))
            text += "\n\nCould not list shares. Open the server to retry or sign in.";
        else if (Network::server(url))
            text += "\n\nOpen the server to browse its shares.";
        else if (!local.isEmpty() && local != url)
            text += "\n\nMounted at " + local;
        details->setText(text);
        return;
    }
    if (ids.size() != 1) {
        details->setText(ids.isEmpty() ? "Select a file to inspect" : info->text());
        return;
    }
    auto e = inspectedEntry(ids.first());
    if (path.isEmpty() && !showingRecent()) {
        details->setText(Locations::child(remote, e.name.toString()));
        return;
    }
    inspectedFile = QDir(path).filePath(e.name.toString());
    propertiesBox->show();
    pic->setPixmap(e.symbol().pixmap(22, 22));
    auto date = [](QLabel *value, quint64 t) {
        const auto dt = QDateTime::fromSecsSinceEpoch(t);
        value->setText(t ? dt.toString("MMM d, yyyy") : "—");
        value->setToolTip(t ? dt.toString("yyyy-MM-dd HH:mm:ss") : "Unavailable");
    };
    fileName->setText(QFileInfo(inspectedFile).fileName());
    fileName->setToolTip(publicLocation(inspectedFile).toHtmlEscaped());
    typeValue->setText(e.kind == 0 && !e.ext().isEmpty()
                           ? (e.ext() == "pdf" ? "PDF document" : e.type() + " file")
                           : e.type());
    sizeValue->setText(e.kind == 1 ? "—" : bytes(e.size));
    date(modifiedValue, e.modified);
    date(createdValue, e.created);
    auto location = publicLocation(QFileInfo(inspectedFile).absolutePath());
    where->setText(fontMetrics().elidedText(labelOf(location), Qt::ElideMiddle, 140).replace("&", "&&"));
    where->setToolTip(location.toHtmlEscaped());
    tagBar->setVisible(!readOnlyLocation() && (e.kind == 0 || e.kind == 1));
    editTags->setEnabled(false);
    editTags->setToolTip("Edit tags");
    if (!tagBar->isHidden())
        loadTags(id);
    details->setText("No preview available");
    if (e.kind != 0)
        return;
    if (videoFormats().contains(e.ext()) || audioFormats().contains(e.ext())) {
        details->hide();
        auto body = inspectionScroll->widget();
        playback = new MediaPreview(body, mediaFields, inspectedFile, e);
        static_cast<QVBoxLayout *>(body->layout())->insertWidget(0, playback, 1);
        return;
    }
    if (e.ext() == "pdf") {
        // A directory refresh can restart the preview while a page is rendering.
        pageIndex = inspectedFile == previousFile ? qMax(1, previousPageIndex) : 1;
        details->setText("Reading PDF…");
        pdfJob("pdfinfo", {inspectedFile}, [this](QByteArray output) {
            static const QRegularExpression pages(R"((?m)^Pages:\s+(\d+))");
            pageTotal = pages.match(QString::fromUtf8(output)).captured(1).toInt();
            if (pageTotal > 0)
                renderPage(qMin(pageIndex, pageTotal));
            else
                details->setText("Could not read the page count.");
        });
        return;
    }
    const bool textPreview = prefs.value("textPreview", true).toBool();
    const quint64 imageLimit = prefs.value("imageLimit", 32).toUInt() * 1024ULL * 1024;
    if (imageFormats().contains(e.ext())) {
        inspectImage(id, imageLimit && e.size <= imageLimit);
        return;
    }
    if (!textPreview)
        return;
    Extension renderer;
    for (const auto &extension : inspectors) {
        if (extension.enabled(prefs) && extension.types(prefs).contains(e.ext())) {
            renderer = extension;
            break;
        }
    }
    const int limit = renderer.renderer() ? DocumentView::MaxText : 32768;
    QString full = inspectedFile;
    struct PreviewData {
        QString text;
        bool changed = false;
    };
    const auto fileSize = e.size;
    const auto extension = e.ext();
    auto worker = new QFutureWatcher<PreviewData>(this);
    connect(worker, &QFutureWatcherBase::finished, this, [=, this] {
        worker->deleteLater();
        if (id != previewId)
            return;
        auto [text, changed] = worker->result();
        if (!text.isEmpty()) {
            details->hide();
            preview->present(text, changed ? QString() : renderer.program, fileSize > quint64(limit), extension);
            if (changed) {
                preview->notice->setText("Renderer missing or changed. Reinstall it in Extensions.");
                preview->notice->show();
            }
        } else if (!fileSize)
            details->setText("Empty file");
    });
    worker->setFuture(QtConcurrent::run([full, limit, renderer]() -> PreviewData {
        QFile f(full);
        if (!f.open(QIODevice::ReadOnly))
            return {};
        auto d = f.read(limit);
        if (d.contains('\0'))
            return {};
        return {QString::fromUtf8(d), renderer.renderer() && !renderer.approved()};
    }));
}
