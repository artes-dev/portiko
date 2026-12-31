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
void settings() {
    if (thinking) {
        say("Wait for the current request to finish");
        return;
    }
    QDialog dlg(this);
    dlg.setWindowTitle("Bloodfile settings");
    dlg.resize(590, 410);
    auto v = column(&dlg, 22);
    v->setSpacing(12);
    v->addWidget(label("File assistant", "title"));
    auto provider = new QComboBox;
    provider->addItems({"Offline commands", "On-device GGUF  ·  llama.cpp",
                        "Local OpenAI-compatible server", "Cloud  ·  bring your own key"});
    provider->setCurrentIndex(mode());
    v->addWidget(provider);
    auto stack = new QStackedWidget;
    v->addWidget(stack);
    auto examples = label("No model or network required.\n\nTry “number files by creation date”, “find "
                          ".pdf”,\n“prefix draft-”, “lowercase filenames” or “replace old with new”.");
    stack->addWidget(examples);
    auto managed = new QWidget;
    auto mv = column(managed);
    stack->addWidget(managed);
    auto field = [&](QString name, QString setting, QString fallback) {
        mv->addWidget(label(name, "small"));
        auto r = row();
        mv->addLayout(r);
        auto e = new QLineEdit(prefs.value(setting, fallback).toString());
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
    auto apis = new QWidget;
    auto av = column(apis);
    stack->addWidget(apis);
    auto url = new QLineEdit;
    auto model = new QLineEdit;
    auto secret = new QLineEdit;
    secret->setEchoMode(QLineEdit::Password);
    secret->setPlaceholderText("Session only or BLOODFILE_API_KEY");
    av->addWidget(label("Chat completions URL", "small"));
    av->addWidget(url);
    av->addWidget(label("Model ID", "small"));
    av->addWidget(model);
    av->addWidget(secret);
    auto privacy = label("", "small");
    privacy->setWordWrap(true);
    v->addWidget(privacy);
    auto change = [&](int n) {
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
    auto dense = new QCheckBox("Compact rows");
    dense->setChecked(prefs.value("dense", false).toBool());
    v->addWidget(dense);
    auto b = new QDialogButtonBox(QDialogButtonBox::Save | QDialogButtonBox::Cancel);
    v->addWidget(b);
    connect(b, &QDialogButtonBox::rejected, &dlg, &QDialog::reject);
    connect(b, &QDialogButtonBox::accepted, &dlg, [&] {
        int n = provider->currentIndex();
        bool cloud = n == 3;
        if (n == 1 &&
            (!QFileInfo(server->text()).isAbsolute() || !QFileInfo(server->text()).isExecutable() ||
             !QFileInfo(modelFile->text()).isFile())) {
            problem("Choose llama-server and a GGUF file.");
            return;
        }
        if (n >= 2 && (!validEndpoint(QUrl(url->text()), cloud) || model->text().trimmed().isEmpty())) {
            problem("Enter a model and a valid endpoint. Local servers must use loopback. Cloud requires "
                    "HTTPS.");
            return;
        }
        prefs.setValue("server", server->text());
        prefs.setValue("gguf", modelFile->text());
        if (n >= 2) {
            prefs.setValue(cloud ? "cloudUrl" : "localUrl", url->text());
            prefs.setValue(cloud ? "cloudModel" : "localModel", model->text());
        }
        key = secret->text();
        prefs.setValue("mode", n);
        prefs.setValue("dense", dense->isChecked());
        list->verticalHeader()->setDefaultSectionSize(dense->isChecked() ? 29 : 38);
        stopLocal();
        engine->setText("  " + modeLabel());
        dlg.accept();
    });
    dlg.exec();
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
    if (pending)
        say("Preparing preview…");
    else
        say("Ctrl+K   Ask     ·     F4   Terminal");
}
void requestFailed(QString msg) {
    waitState(false);
    problem(msg);
}
void startModel(Fn ready, int retries = 120) {
    if (!retries) {
        stopLocal();
        requestFailed("Local model startup timed out.");
        return;
    }
    if (!local) {
        QTcpServer freePort;
        if (!freePort.listen(QHostAddress::LocalHost)) {
            requestFailed("Cannot allocate local port");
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
        requestFailed("Could not start llama-server. Check the model and executable in Settings.");
        return;
    }
    QNetworkRequest req(QUrl(QString("http://127.0.0.1:%1/health").arg(localPort)));
    req.setRawHeader("Authorization", "Bearer " + serverSecret.toUtf8());
    req.setAttribute(QNetworkRequest::RedirectPolicyAttribute, QNetworkRequest::ManualRedirectPolicy);
    req.setTransferTimeout(1200);
    auto res = network.get(req);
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
        requestFailed("Check the provider URL.");
        return;
    }
    auto secret = managed ? serverSecret : cloud ? (key.isEmpty() ? envKey : key) : QString();
    if (cloud && secret.isEmpty()) {
        requestFailed("Enter your cloud API key in Settings.");
        return;
    }
    QNetworkRequest req(endpoint);
    // Support private OpenAI-compatible deployments without changing system trust.
    auto caPath = qEnvironmentVariable("BLOODFILE_CA_FILE");
    if (endpoint.scheme() == "https" && !caPath.isEmpty()) {
        QFile pem(caPath);
        if (!QDir::isAbsolutePath(caPath) || !pem.open(QIODevice::ReadOnly)) {
            requestFailed("BLOODFILE_CA_FILE must name a readable absolute PEM path.");
            return;
        }
        const auto roots = QSslCertificate::fromDevice(&pem);
        if (roots.isEmpty()) {
            requestFailed("No CA certificates found in BLOODFILE_CA_FILE.");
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
    say("Interpreting with " + modeLabel() + "…");
    auto res = network.post(req, json(payload));
    connect(res, &QNetworkReply::finished, this, [=, this] {
        res->deleteLater();
        if (res->error() != QNetworkReply::NoError) {
            requestFailed(res->errorString());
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
void askFiles() {
    auto text = prompt->text().trimmed();
    if (mutation || thinking)
        return;
    if (text.isEmpty()) {
        prompt->setFocus();
        say("Try “number files by creation date”");
        return;
    }
    if (scanner || !search.isEmpty()) {
        problem("Wait for the folder to load and exit recursive search first.");
        return;
    }
    if (mode() == 3 && QMessageBox::question(
                           this, "Send prompt?",
                           QString("Send only the typed prompt and task instructions to %1?")
                               .arg(QUrl(prefs.value("cloudUrl").toString()).host()),
                           QMessageBox::Yes | QMessageBox::Cancel, QMessageBox::Cancel) != QMessageBox::Yes)
        return;
    int gen = generation;
    auto names = selection();
    bool subset = !names.empty();
    if (!subset)
        for (int i = 0; i < sorted.rowCount(); ++i)
            names << sorted.index(i, 0).data().toString();
    if (names.isEmpty()) {
        say("No files in view");
        return;
    }
    waitState(true);
    auto fail = [this](QString msg) { requestFailed(msg); };
    auto result = [=, this](QByteArray reply) {
        if (gen != generation) {
            requestFailed("Folder changed. Ask again.");
            return;
        }
        auto intent = QJsonDocument::fromJson(reply).object();
        if (!intent.contains("action")) {
            requestFailed("No valid action returned. Try rephrasing or use Offline commands.");
            return;
        }
        QJsonObject request{{"intent", intent}, {"files", array(names)}};
        job(
            {"--plan", path}, json(request),
            [=, this](QByteArray plan) {
                waitState(false);
                if (gen != generation) {
                    say("Folder changed. Ask again.");
                    return;
                }
                auto steps = QJsonDocument::fromJson(plan).array();
                if (intent["action"] == "find") {
                    QStringList found;
                    for (auto item : steps)
                        found << item.toObject()["before"].toString();
                    selectNames(found, true);
                    active()->setFocus();
                    say(QString("%1 matches selected").arg(found.size()));
                    return;
                }
                QString scope = subset ? "selection" : "visible files";
                confirm(plan, path,
                        QString("%1  ·  %2  ·  %3")
                            .arg(scope, intent["action"].toString(), intent["order"].toString("name")),
                        false);
            },
            fail);
    };
    if (mode() == 0) {
        job({"--offline"}, text.toUtf8(), result, fail);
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
    dlg.setStyleSheet("QDialog{border:1px solid #405169;}");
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
