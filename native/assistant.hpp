QNetworkAccessManager &network() {
    if (!manager)
        manager.emplace().setProxy(QNetworkProxy::NoProxy);
    return *manager;
}
// The model only sees the request and the protocol. The Blood backend owns
// discovery, validation, collision handling, actual filenames and undo.
int mode() {
    return prefs.value("mode", 0).toInt();
}
QString modeLabel() {
    return QStringList{"Offline", "Local AI", "Local API", "Cloud"}.value(mode());
}
void stopLocal() {
    if (!local)
        return;
    if (local->state() != QProcess::NotRunning) {
        local->terminate();
        if (!local->waitForFinished(1200)) {
            local->kill();
            local->waitForFinished(500);
        }
    }
    local->deleteLater();
    local = nullptr;
}
std::function<bool()> assistantSettings(QDialog &dlg, QVBoxLayout *v, QDialogButtonBox *buttons) {
    auto provider = new QComboBox;
    provider->setObjectName("provider");
    provider->setAccessibleName("Assistant Provider");
    provider->addItems({"Offline commands", "On-device GGUF  ·  llama.cpp",
                        "Local OpenAI-compatible server", "Cloud  ·  bring your own key"});
    provider->setCurrentIndex(mode());
    v->addWidget(provider);
    auto stack = new QStackedWidget;
    v->addWidget(stack);
    auto examples = label("No model or network required.\n\nTry “What's in this folder?”, “find .pdf”,"
                          "\n“number files by creation date” or “replace old with new”.");
    stack->addWidget(examples);
    auto managed = new QWidget;
    auto mv = column(managed);
    stack->addWidget(managed);
    auto field = [&](QString name, QString setting, QString fallback) {
        mv->addWidget(label(name, "small"));
        auto r = row();
        mv->addLayout(r);
        auto e = new QLineEdit(prefs.value(setting, fallback).toString());
        e->setObjectName(setting);
        e->setAccessibleName(name);
        r->addWidget(e);
        r->addWidget(button("folder", "", "Browse", [&, e] {
            auto file = QFileDialog::getOpenFileName(&dlg, "Select file", e->text());
            if (!file.isEmpty())
                e->setText(file);
        }));
        return e;
    };
    auto server =
        field("llama-server executable", "server", QStandardPaths::findExecutable("llama-server"));
    auto modelFile = field("Model file (.gguf)", "gguf", "");
    auto provision = new QPushButton("Set up local AI   ·   1.56 GB");
    provision->setObjectName("provision");
    provision->setAutoDefault(false);
    mv->addSpacing(5);
    mv->addWidget(provision);
    auto status =
        label("Downloads verified llama.cpp and MiniCPM5 2B files from GitHub and Hugging Face.", "small");
    status->setWordWrap(true);
    mv->addWidget(status);
    mv->addStretch();
    auto installer = new QProcess(&dlg);
    // The helper can have a downloader in flight. Cancel both when leaving this dialog.
    installer->setChildProcessModifier([] { ::setpgid(0, 0); });
    auto stop = [installer] {
        if (installer->state() == QProcess::Starting)
            installer->waitForStarted(1000);
        if (auto pid = installer->processId(); pid > 0)
            ::kill(-pid, SIGTERM);
    };
    connect(&dlg, &QDialog::rejected, installer, [=, &dlg] {
        installer->disconnect(&dlg);
        stop();
    });
    auto finished = [=](bool ok) {
        const auto paths =
            QString::fromUtf8(installer->readAllStandardOutput()).split('\n', Qt::SkipEmptyParts);
        if (ok && paths.size() == 2) {
            server->setText(paths[0]);
            modelFile->setText(paths[1]);
            status->setText("Ready. Save to use the on-device model.");
        } else {
            const auto reason = installer->property("diagnostic").toString();
            status->setText(reason.isEmpty()
                                ? "Setup interrupted. Check your connection and disk space, then retry."
                                : reason.left(220));
            status->setToolTip(reason.toHtmlEscaped());
        }
        buttons->button(QDialogButtonBox::Save)->setEnabled(true);
        provider->setEnabled(true);
        provision->setText("Set up local AI   ·   1.56 GB");
    };
    connect(installer, &QProcess::finished, &dlg, [=](int code, QProcess::ExitStatus exit) {
        finished(exit == QProcess::NormalExit && code == 0);
    });
    connect(installer, &QProcess::errorOccurred, &dlg, [=](QProcess::ProcessError err) {
        if (err == QProcess::FailedToStart)
            finished(false);
    });
    connect(installer, &QProcess::readyReadStandardError, &dlg, [=] {
        auto progress = QString::fromUtf8(installer->readAllStandardError())
                            .trimmed()
                            .section('\r', -1)
                            .section('\n', -1);
        if (progress.startsWith("Portiko setup failed.") || progress == "Setup cancelled.")
            installer->setProperty("diagnostic", progress);
        if (!progress.isEmpty())
            status->setText(status->fontMetrics().elidedText(progress, Qt::ElideMiddle, 460));
    });
    connect(provision, &QPushButton::clicked, &dlg, [=] {
        if (installer->state() != QProcess::NotRunning) {
            stop();
            return;
        }
        provider->setEnabled(false);
        buttons->button(QDialogButtonBox::Save)->setEnabled(false);
        provision->setText("Cancel setup");
        installer->setProperty("diagnostic", {});
        status->setToolTip({});
        status->setText("Checking local files…");
        installer->start(QCoreApplication::applicationDirPath() + "/setup-ai", {"--paths"});
    });
    auto apis = new QWidget;
    auto av = column(apis);
    stack->addWidget(apis);
    auto url = new QLineEdit;
    auto model = new QLineEdit;
    auto secret = new QLineEdit;
    secret->setEchoMode(QLineEdit::Password);
    url->setAccessibleName("Server URL");
    model->setAccessibleName("Model ID");
    secret->setAccessibleName("API Key");
    secret->setPlaceholderText("Session only or BLOODFILE_API_KEY");
    av->addWidget(label("Chat completions URL", "small"));
    av->addWidget(url);
    av->addWidget(label("Model ID", "small"));
    av->addWidget(model);
    av->addWidget(secret);
    auto privacy = label("", "small");
    privacy->setWordWrap(true);
    v->addWidget(privacy);
    auto change = [=, this](int n) {
        stack->setCurrentIndex(qMin(n, 2));
        secret->setVisible(n == 3);
        secret->clear();
        if (n == 3 && mode() == 3)
            secret->setText(key);
        bool cloud = n == 3;
        url->setText(prefs
                         .value(cloud ? "cloudUrl" : "localUrl",
                                cloud ? "https://api.openai.com/v1/chat/completions"
                                      : "http://127.0.0.1:11434/v1/chat/completions")
                         .toString());
        model->setText(
            prefs.value(cloud ? "cloudModel" : "localModel", cloud ? "" : "qwen3:1.7b").toString());
        privacy->setText(
            cloud ? "Only your typed prompt, the model ID and task instructions go to this HTTPS endpoint. "
                    "Never paste secrets into prompts. No directory listing or file contents are included."
                  : "Requests stay on this device. The GGUF option starts a private CPU server on demand. "
                    "Only run trusted executables and models.");
    };
    connect(url, &QLineEdit::textEdited, secret, &QLineEdit::clear);
    connect(provider, &QComboBox::currentIndexChanged, &dlg, change);
    change(mode());
    const auto initialServer = server->text(), initialModel = modelFile->text();
    return [=, this] {
        int n = provider->currentIndex();
        bool cloud = n == 3;
        bool pathsChanged = server->text() != initialServer || modelFile->text() != initialModel;
        bool changed = n != mode() || (n == 1 && pathsChanged) ||
                       (n >= 2 && (url->isModified() || model->isModified() || secret->text() != key));
        if (!changed)
            return true;
        if (n == 1 &&
            (!QFileInfo(server->text()).isAbsolute() || !QFileInfo(server->text()).isFile() ||
             !QFileInfo(server->text()).isExecutable() || !QFileInfo(modelFile->text()).isFile())) {
            problem("Choose llama-server and a GGUF file, or use Set up local AI.");
            return false;
        }
        if (n >= 2 && (!validEndpoint(QUrl(url->text()), cloud) || model->text().trimmed().isEmpty())) {
            problem("Enter a model and a valid endpoint. Local servers must use loopback. Cloud requires "
                    "HTTPS.");
            return false;
        }
        if (n == 1) {
            prefs.setValue("server", server->text());
            prefs.setValue("gguf", modelFile->text());
        }
        if (n >= 2) {
            prefs.setValue(cloud ? "cloudUrl" : "localUrl", url->text());
            prefs.setValue(cloud ? "cloudModel" : "localModel", model->text());
        }
        key = secret->text();
        prefs.setValue("mode", n);
        stopLocal();
        updateProvider();
        return true;
    };
}
bool validEndpoint(QUrl u, bool cloud) {
    if (!u.isValid() || u.host().isEmpty() || !u.userInfo().isEmpty() || u.hasQuery() || u.hasFragment())
        return false;
    if (cloud)
        return u.scheme() == "https";
    return (u.scheme() == "http" || u.scheme() == "https") &&
           (u.host() == "localhost" || QHostAddress(u.host()).isLoopback());
}
void waitState(bool pending) {
    if (!pending && local)
        retire.start(300000);
    thinking = pending;
    send->setEnabled(!pending);
    prompt->setReadOnly(pending);
    if (pending) {
        requestGeneration = generation;
        answerBox->hide();
        say("Reading request…");
    } else
        say({});
}
bool requestCurrent() {
    if (requestGeneration == generation)
        return true;
    waitState(false);
    say("Folder changed. Ask again.");
    return false;
}
void showAnswer(QString msg) {
    if (!requestCurrent())
        return;
    waitState(false);
    answerText->setText(msg);
    answerBox->show();
    if (prompt->hasFocus())
        prompt->selectAll();
}
void startModel(Fn ready, int retries = 120) {
    if (!retries) {
        stopLocal();
        showAnswer("Local model startup timed out.");
        return;
    }
    if (!local) {
        QTcpServer freePort;
        if (!freePort.listen(QHostAddress::LocalHost)) {
            showAnswer("Cannot allocate local port");
            return;
        }
        localPort = freePort.serverPort();
        freePort.close();
        local = new QProcess(this);
        local->setChildProcessModifier([] { prctl(PR_SET_PDEATHSIG, SIGTERM); });
        serverSecret = QUuid::createUuid().toString(QUuid::Id128);
        auto env = QProcessEnvironment::systemEnvironment();
        env.remove("BLOODFILE_API_KEY");
        env.insert("LLAMA_API_KEY", serverSecret);
        local->setProcessEnvironment(env);
        local->setStandardOutputFile(QProcess::nullDevice());
        local->setStandardErrorFile(QProcess::nullDevice());
        local->start(prefs.value("server").toString(),
                     {"-m", prefs.value("gguf").toString(), "--host", "127.0.0.1", "--port",
                      QString::number(localPort), "-ngl", "0", "-c", "4096", "-t", "6", "--parallel", "1",
                      "--alias", "local"});
        say("Loading local model…");
    } else if (local->state() == QProcess::NotRunning) {
        stopLocal();
        showAnswer("Could not start llama-server. Check the model and executable in Settings.");
        return;
    }
    QNetworkRequest req(QUrl(QString("http://127.0.0.1:%1/health").arg(localPort)));
    req.setRawHeader("Authorization", "Bearer " + serverSecret.toUtf8());
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setTransferTimeout(1200);
    auto res = network().get(req);
    connect(res, &QNetworkReply::finished, this, [=, this] {
        res->deleteLater();
        if (res->attribute(QNetworkRequest::HttpStatusCodeAttribute).toInt() == 200) {
            ready();
            return;
        }
        QTimer::singleShot(200, this, [=, this] { startModel(ready, retries - 1); });
    });
}
void complete(QString text, QByteArray instructions, Reply done) {
    bool managed = mode() == 1, cloud = mode() == 3;
    QUrl endpoint(managed ? QString("http://127.0.0.1:%1/v1/chat/completions").arg(localPort)
                          : prefs.value(cloud ? "cloudUrl" : "localUrl").toString());
    if (!validEndpoint(endpoint, cloud)) {
        showAnswer("Check the provider URL.");
        return;
    }
    auto secret = managed ? serverSecret : cloud ? (key.isEmpty() ? envKey : key) : QString();
    if (cloud && secret.isEmpty()) {
        showAnswer("Enter your cloud API key in Settings.");
        return;
    }
    QNetworkRequest req(endpoint);
    // Support private OpenAI-compatible deployments without changing system trust.
    auto caPath = qEnvironmentVariable("BLOODFILE_CA_FILE");
    if (endpoint.scheme() == "https" && !caPath.isEmpty()) {
        QFile pem(caPath);
        if (!QDir::isAbsolutePath(caPath) || !pem.open(QIODevice::ReadOnly)) {
            showAnswer("BLOODFILE_CA_FILE must name a readable absolute PEM path.");
            return;
        }
        const auto roots = QSslCertificate::fromDevice(&pem);
        if (roots.isEmpty()) {
            showAnswer("No CA certificates found in BLOODFILE_CA_FILE.");
            return;
        }
        auto tls = req.sslConfiguration();
        tls.addCaCertificates(roots);
        req.setSslConfiguration(tls);
    }
    req.setTransferTimeout(60000);
    req.setHeader(QNetworkRequest::ContentTypeHeader, "application/json");
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    if (!secret.isEmpty())
        req.setRawHeader("Authorization", "Bearer " + secret.toUtf8());
    QString model = managed ? "local" : prefs.value(cloud ? "cloudModel" : "localModel").toString();
    QJsonArray messages{QJsonObject{{"role", "system"}, {"content", QString::fromUtf8(instructions)}},
                        QJsonObject{{"role", "user"}, {"content", text}}};
    QJsonObject payload{{"model", model},
                        {"messages", messages},
                        {"response_format", QJsonObject{{"type", "json_object"}}},
                        {"temperature", 0},
                        {"max_tokens", 384}};
    if (managed)
        payload["chat_template_kwargs"] = QJsonObject{{"enable_thinking", false}};
    if (cloud &&
        QMessageBox::question(
            this, "Send prompt?",
            QString("Send only the typed prompt and task instructions to %1?").arg(endpoint.host()),
            QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes) {
        waitState(false);
        return;
    }
    if (!requestCurrent())
        return;
    say("Interpreting with " + modeLabel() + "…");
    auto res = network().post(req, json(payload));
    connect(res, &QNetworkReply::finished, this, [=, this] {
        res->deleteLater();
        if (res->error() != QNetworkReply::NoError) {
            showAnswer(res->errorString());
            return;
        }
        auto msg = QJsonDocument::fromJson(res->readAll())["choices"][0]["message"]["content"]
                       .toString()
                       .trimmed();
        if (msg.startsWith("```"))
            msg = msg.section('\n', 1, -2);
        done(msg.toUtf8());
    });
}
bool isQuestion(const QJsonObject &intent) {
    return intent["action"] == "summary" || intent["action"] == "count";
}
void answerFolder(QJsonObject intent, const QStringList &selected) {
    auto name = intent.value("text").toString();
    const bool useSelection = intent.value("selected").toBool();
    if (useSelection) {
        if (selected.size() != 1) {
            showAnswer("Select one folder, then ask again.");
            return;
        }
        name = selected.front();
    }
    // Only resolve names from this pane's listing, independent of its quick filter.
    // An exact spelling wins. Never guess between two case-insensitive matches.
    QString target;
    if (!name.isEmpty()) {
        bool ambiguous = false;
        for (const auto &entry : std::as_const(files.rows)) {
            if (entry.kind != 1 || (!hidden && entry.name.startsWith('.')))
                continue;
            if (entry.name == name) {
                target = name;
                ambiguous = false;
                break;
            }
            if (!useSelection && entry.name.compare(name, Qt::CaseInsensitive) == 0) {
                ambiguous = !target.isEmpty();
                target = entry.name;
            }
        }
        if (ambiguous) {
            showAnswer("Several folders match. Use the exact capitalization of the folder name.");
            return;
        }
        if (target.isEmpty() && (useSelection || labelOf(path).compare(name, Qt::CaseInsensitive))) {
            showAnswer(useSelection
                           ? "Select a folder, then ask again."
                           : "I couldn't find that folder here. Check its name or open its parent folder.");
            return;
        }
    }
    say("Reading folder…");
    job(
        {"--answer", path, hidden ? "h" : ""},
        json({{"action", intent["action"]},
              {"text", target},
              {"extension", intent["extension"].toString()},
              {"category", intent["category"].toString()}}),
        [this](QByteArray out) { showAnswer(QString::fromUtf8(out)); },
        [this](QString msg) { showAnswer(msg); });
}
void askFiles() {
    if (!requireFolder())
        return;
    auto text = prompt->text().trimmed();
    if (mutation || thinking)
        return;
    if (text.isEmpty()) {
        prompt->setFocus();
        say("Try “What's in this folder?”");
        return;
    }
    if (scanner || !search.isEmpty()) {
        problem("Wait for the folder to load and exit recursive search first.");
        return;
    }
    auto selected = selection();
    auto query = filter->text();
    waitState(true);
    auto fail = [this](QString msg) { showAnswer(msg); };
    auto result = [=, this](QByteArray reply) {
        if (!requestCurrent())
            return;
        auto intent = QJsonDocument::fromJson(reply).object();
        if (isQuestion(intent)) {
            answerFolder(intent, selected);
            return;
        }
        if (!intent.contains("action") || intent["action"] == "unsupported") {
            showAnswer("I can describe a folder, count files, find items or preview a rename. Try “What's "
                       "in this folder?”");
            return;
        }
        if (query != filter->text()) {
            showAnswer("The filter changed. Ask again.");
            return;
        }
        auto names = selected;
        bool subset = !names.empty();
        if (!subset)
            for (int i = 0; i < sorted.rowCount(); ++i)
                names << sorted.index(i, 0).data().toString();
        if (names.isEmpty()) {
            showAnswer("There are no items in this view.");
            return;
        }
        QJsonObject request{{"intent", intent}, {"files", array(names)}};
        job(
            {"--plan", path}, json(request),
            [=, this](QByteArray plan) {
                if (!requestCurrent())
                    return;
                auto steps = QJsonDocument::fromJson(plan).array();
                if (intent["action"] == "find") {
                    QStringList found;
                    for (auto item : steps)
                        found << item.toObject()["before"].toString();
                    selectNames(found, true);
                    active()->setFocus();
                    showAnswer(found.isEmpty() ? "I couldn't find any matching items."
                               : found.size() == 1
                                   ? "I found and selected one match."
                                   : QString("I found and selected %1 matches.").arg(found.size()));
                    return;
                }
                waitState(false);
                QString scope = subset ? "selection" : "visible files";
                confirm(plan, path,
                        QString("%1  ·  %2  ·  %3")
                            .arg(scope, intent["action"].toString(), intent["order"].toString("name")),
                        false);
            },
            fail);
    };
    // Simple folder questions stay local in every mode, even without a model.
    job(
        {"--offline"}, text.toUtf8(),
        [=, this](QByteArray parsed) {
            if (!requestCurrent())
                return;
            if (mode() == 0 || isQuestion(QJsonDocument::fromJson(parsed).object())) {
                result(parsed);
                return;
            }
            job(
                {"--instructions"}, {},
                [=, this](auto rules) {
                    auto begin = [=, this] { complete(text, rules, result); };
                    if (mode() == 1)
                        startModel(begin);
                    else
                        begin();
                },
                fail);
        },
        fail);
}
void undoBatch() {
    if (undo.isEmpty()) {
        say("No batch to undo");
        return;
    }
    confirm(undo, undoFolder, "Undo last batch", true);
}
void confirm(QByteArray plan, QString folder, QString scope, bool reverse) {
    if (mutation)
        return;
    auto steps = QJsonDocument::fromJson(plan).array();
    if (steps.isEmpty()) {
        say("Nothing to change");
        return;
    }
    QDialog dlg(this);
    dlg.resize(740, 480);
    dlg.setWindowTitle("Review changes");
    auto v = column(&dlg, 18);
    v->setSpacing(12);
    v->addWidget(
        label(QString("%1  ·  %2 files").arg(reverse ? "Restore names" : "Review rename").arg(steps.size()),
              "title"));
    auto l = label(folder + "   /   " + scope, "small");
    l->setWordWrap(true);
    v->addWidget(l);
    auto table = new QTableView;
    auto model = new QStandardItemModel(table);
    model->setHorizontalHeaderLabels({"Current name", "New name"});
    for (auto value : steps) {
        auto obj = value.toObject();
        auto target = new QStandardItem(obj["after"].toString());
        target->setForeground(QColor(accent));
        auto current = new QStandardItem(obj["before"].toString());
        for (auto item : {current, target})
            item->setToolTip(item->text().toHtmlEscaped());
        model->appendRow({current, target});
    }
    table->setModel(model);
    table->setEditTriggers(QAbstractItemView::NoEditTriggers);
    table->setShowGrid(false);
    table->verticalHeader()->hide();
    table->horizontalHeader()->setFixedHeight(34);
    table->horizontalHeader()->setSectionResizeMode(QHeaderView::Stretch);
    v->addWidget(table, 1);
    auto line = row();
    v->addLayout(line);
    line->addWidget(label("Existing names will never be overwritten.", "small"));
    line->addStretch();
    auto cancel = button("", "Cancel", "Cancel", [&] { dlg.reject(); }, "outline");
    line->addWidget(cancel);
    cancel->setDefault(true);
    auto ok =
        button("", reverse ? "Restore names" : "Apply rename", "Confirm", [&] { dlg.accept(); }, "primary");
    ok->setAutoDefault(false);
    line->addWidget(ok);
    if (!dlg.exec())
        return;
    mutation = true;
    say("Applying…");
    job(
        {"--apply", folder}, plan,
        [=, this](auto out) {
            mutation = false;
            undo = reverse ? QByteArray() : out;
            undoFolder = folder;
            if (folder == path)
                load(true);
            active()->setFocus();
            prompt->clear();
            say(reverse ? "Names restored" : "Renamed  ·  Ctrl+Z to undo");
        },
        [this](QString msg) {
            mutation = false;
            load(true);
            problem(msg);
        });
}
