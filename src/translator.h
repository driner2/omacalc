#pragma once

#include <QFileSystemWatcher>
#include <QHash>
#include <QJsonValue>
#include <QLocale>
#include <QReadWriteLock>
#include <QTimer>
#include <QTranslator>
#include <QVariantList>

// Follows the language picked under Omarchy's Setup > Language. Catalogs are
// flat JSON objects from English source text to translation, one per Omarchy
// language code (i18n/da.json, i18n/pt-BR.json), so QML keeps plain
// qsTr("Save") and C++ keeps tr("Save"). A counted string,
// qsTr("%n clips", "", count), maps to an object of plural forms keyed by
// CLDR category ({"one": "%n klip", "other": "%n klip"}).
class Translator : public QTranslator {
    Q_OBJECT
    Q_PROPERTY(QString language READ language NOTIFY changed)
    // A language picked in the app itself, or empty to follow Omarchy.
    Q_PROPERTY(QString override READ override NOTIFY changed)
    Q_PROPERTY(QString omarchyLanguage READ omarchyLanguage NOTIFY changed)

public:
    explicit Translator(const QString &languageFile = {}, const QString &catalogDirectory = ":/i18n",
                        QObject *parent = nullptr);
    ~Translator() override;

    QString language() const;
    QString override() const { return m_override; }
    QString omarchyLanguage() const { return readLanguage(m_languageFile); }

    // Shows the app in this language whatever Omarchy is set to, or follows
    // Omarchy again for an empty code. choose() also keeps the pick for the
    // next launch.
    void setOverride(const QString &code);
    Q_INVOKABLE void choose(const QString &code);
    static QString savedOverride();
    // Omarchy's languages that have a catalog here, in Omarchy's order:
    // [{code, name, englishName, coverage}], the name in the language
    // itself and coverage the percentage of the interface translated.
    Q_INVOKABLE QVariantList languages() const;
    bool isEmpty() const override;
    QString translate(const char *context, const char *sourceText, const char *disambiguation = nullptr,
                      int n = -1) const override;

    static QString readLanguage(const QString &path);
    static QString pluralCategory(const QString &language, long long count);
    static QLocale formatLocale(const QString &language);

signals:
    void changed();

private:
    void reload();

    QString m_languageFile;
    QString m_override;
    QString m_catalogDirectory;
    // A translation, and the language whose catalog it came from, so a
    // counted string falling back to English takes English plural rules.
    struct Entry {
        QJsonValue value;
        QString language;
    };

    // translate() also runs on worker threads (an app's background errors),
    // while a language switch replaces the catalog on the GUI thread.
    mutable QReadWriteLock m_lock;
    QString m_language;
    QHash<QString, Entry> m_strings;
    QFileSystemWatcher m_watcher;
    QTimer m_debounce;
};
