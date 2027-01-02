#include <QtWidgets>
#include "../native/extensions.hpp"

static void expect(bool ok, const char *message) {
    if (!ok)
        qFatal("%s", message);
}

int main(int argc, char **argv) {
    QCoreApplication app(argc, argv);
    QTemporaryDir tmp;
    expect(tmp.isValid(), "Temporary profile unavailable");
    QSettings prefs(tmp.filePath("prefs.ini"), QSettings::IniFormat);
    const QString folder = tmp.filePath("plugins");
    auto manifest = QJsonDocument::fromJson(R"({
      "version":1, "name":"Photo tools",
      "commands":[
        {"id":"size","label":"Image dimensions","menus":["context","tools","context"],
         "when":"files","extensions":["png","jpg"],"icon":"image","result":"status"},
        {"id":"all","label":"Select photos","menus":["edit"],"when":"background","result":"select"}
      ]
    })")
                        .object();
    Extension e;
    expect(Extension::manifest(manifest, e) && !e.renderer() && e.commands.size() == 2,
           "Command parsing failed");
    const ExtensionContext empty{"/tmp", {}, 0, 0, {}};
    const ExtensionContext images{"/tmp", {"one.PNG", "two.jpg"}, 2, 0, {"png", "jpg"}};
    const ExtensionContext mixed{"/tmp", {"one.PNG", "dir"}, 1, 1, {"png"}};
    const ExtensionContext dir{"/tmp", {"folder"}, 0, 1, {}};
    auto size = e.commands.first();
    auto all = e.commands.last();
    expect(size.menus.size() == 2 && size.matches(images, "auto") && !size.matches(mixed, "auto") &&
               !size.matches(empty, "auto") && !size.matches(images, "folder") &&
               !size.matches(dir, "auto"),
           "File filter failed");
    auto other = images;
    other.suffixes << "md";
    expect(!size.matches(other, "auto"), "Partial suffix match");
    size.when = "file";
    expect(!size.matches(images, "auto"), "Single-file condition ignored");
    expect(all.matches(empty, "auto") && !all.matches(empty, "required") && !all.matches(images, "folder"),
           "Bad background matching");
    all.when = "folder";
    expect(all.matches(dir, "auto") && !all.matches(mixed, "auto"), "Folder filter failed");
    auto rejects = [&](QString field, QJsonValue value) {
        auto bad = manifest;
        auto commands = bad["commands"].toArray();
        auto first = commands[0].toObject();
        first[field] = value;
        commands[0] = first;
        bad["commands"] = commands;
        Extension candidate;
        expect(!Extension::manifest(bad, candidate), "Bad command accepted");
    };
    rejects("id", "all");
    rejects("label", "Click me\tCtrl+S");
    rejects("result", "shell");
    rejects("when", "maybe");
    rejects("menus", QJsonArray{"context", "misspelled"});
    rejects("extensions", QJsonArray{1});
    rejects("icon", "/tmp/art");
    rejects("when", "folders");
    rejects("inputs", "bad");
    rejects("repository", "true");
    rejects("viewFiles", 1);
    rejects("menus", QJsonArray{"sidebar"});
    rejects("next", "do-anything");
    rejects("inputs", QJsonArray{QJsonObject{{"id", "n"},
                                             {"label", "Value"},
                                             {"type", "integer"},
                                             {"min", 2},
                                             {"max", 10},
                                             {"default", 13}}});
    rejects("inputs", QJsonArray{QJsonObject{{"id", "n"},
                                             {"label", "Value"},
                                             {"type", "choice"},
                                             {"options", QJsonArray{"one", "two"}},
                                             {"default", "three"}}});
    QJsonObject text{{"id", "arg"}, {"label", "Revision"}, {"type", "text"}, {"default", "HEAD"}};
    rejects("inputs", QJsonArray{text, text});
    expect(Extension::validInputs(QJsonArray{text}), "Text argument rejected");
    auto scope = all;
    scope.when = "files-or-background";
    scope.viewFiles = true;
    expect(scope.matches(images, "auto") && scope.matches(empty, "auto") && !scope.matches(mixed, "auto") &&
               !scope.matches(empty, "folder"),
           "Visible file scope bypassed input preferences");
    scope.repository = true;
    expect(!scope.matches(images, "auto"), "Git action allowed outside a repository");
    auto repository = images;
    repository.repository = true;
    expect(scope.matches(repository, "auto"), "Git command missing in a working tree");
    auto write = [](const QString &path, const QByteArray &body) {
        QFile f(path);
        expect(f.open(QFile::WriteOnly) && f.write(body) == body.size(), "Fixture write failed");
    };
    write(tmp.filePath("photos"), "#!/bin/sh\nexit 1\n");
    write(tmp.filePath("photos.json"), QJsonDocument(manifest).toJson());
    Extension candidate;
    expect(Extension::candidate(tmp.filePath("photos.json"), candidate).isEmpty() &&
               candidate.install(folder, prefs).isEmpty(),
           "Manifest import failed");
    prefs.sync();
    auto installed = Extension::actions(folder, prefs).last();
    expect(!installed.bundled && installed.key == candidate.key && installed.name == "Photo tools" &&
               installed.commands.at(1).id == "all" && installed.showCommands(prefs),
           "Command metadata lost on discovery");
    prefs.setValue(installed.key + "/menus", false);
    expect(!installed.showCommands(prefs), "Menu preference ignored");
    Extension plain;
    plain.name = "Plain";
    plain.key = "plain";
    expect(!plain.showCommands(prefs) && plain.actionCommands().first().id.isEmpty(),
           "Legacy action changed");
    puts("Command manifest validation, selection conditions and persistent installation passed");
}
