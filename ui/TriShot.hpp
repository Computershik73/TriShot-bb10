#ifndef TRISHOT_UI_HPP
#define TRISHOT_UI_HPP
#include <QObject>
#include <QString>
#include <QTimer>
#include <bb/system/InvokeManager>

/* What the window shows and changes: the settings and the state are files in the app's data folder (src/trishot.c). */
class TriShot : public QObject
{
    Q_OBJECT
    Q_PROPERTY(bool enabled READ enabled WRITE setEnabled NOTIFY settingsChanged)
    Q_PROPERTY(bool vibrate READ vibrate WRITE setVibrate NOTIFY settingsChanged)
    Q_PROPERTY(bool sound READ sound WRITE setSound NOTIFY settingsChanged)
    Q_PROPERTY(bool ready READ ready NOTIFY stateChanged)
    Q_PROPERTY(QString title READ title NOTIFY stateChanged)
    Q_PROPERTY(QString details READ details NOTIFY stateChanged)
    Q_PROPERTY(bool trouble READ trouble NOTIFY stateChanged)
    Q_PROPERTY(int countdown READ countdown NOTIFY stateChanged)
    Q_PROPERTY(QString version READ version CONSTANT)

public:
    explicit TriShot(QObject *parent = 0);
    bool enabled() const { return m_enabled; }
    bool vibrate() const { return m_vibrate; }
    bool sound() const { return m_sound; }
    bool ready() const { return m_ready; }
    QString title() const { return m_title; }
    QString details() const { return m_details; }
    bool trouble() const { return m_trouble; }
    int countdown() const { return m_countdown; }
    /* The window's words in the phone's language, or in English: ui/strings.txt. */
    Q_INVOKABLE QString t(const QString &key) const;
    void setEnabled(bool on);
    void setVibrate(bool on);
    void setSound(bool on);
    QString version() const { return QString::fromLatin1(TRISHOT_VERSION); }
    Q_INVOKABLE void shootSoon();
    Q_INVOKABLE void copyLog();
    Q_INVOKABLE void openLink(const QString &url);

Q_SIGNALS:
    void settingsChanged();
    void stateChanged();

private Q_SLOTS:
    void look();
    void count();
    void leave();

private:
    static int languageOfPhone();
    QString data(const char *name) const;
    void load();
    void store();
    void startService();
    bool serviceRuns() const;

    bb::system::InvokeManager *m_invoke;
    QTimer m_look, m_count;
    bool m_enabled, m_vibrate, m_sound, m_ready, m_trouble;
    int m_countdown, m_absent, m_waited, m_language;
    QString m_title, m_details;
};
#endif
