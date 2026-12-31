#include "TriShot.hpp"

#include <QCoreApplication>
#include <QDir>
#include <QFile>
#include <QFileInfo>
#include <QLocale>
#include <QStringList>
#include <QUrl>
#include <bb/system/Clipboard>
#include <bb/system/InvokeRequest>
#include <bb/system/InvokeTargetReply>
#include <fcntl.h>
#include <string.h>
#include <sys/stat.h>
#include <unistd.h>

#include "strings.inc"                 /* KEYS and LANGUAGES, of ui/strings.txt */

static int languageOf(const QString &name)
{
    for (int i = 0; i < int(sizeof(LANGUAGES) / sizeof(LANGUAGES[0])); ++i)
        if (name == QLatin1String(LANGUAGES[i].code)) return i;
    return -1;
}

int TriShot::languageOfPhone()
{
    QString name = QLocale().name();
    QFile asked(QDir::homePath() + "/language");         /* (for tests: a code of ui/strings.txt) */
    if (asked.open(QIODevice::ReadOnly)) name = QString::fromLatin1(asked.readAll()).trimmed();
    if (name.startsWith("zh") && (name.contains("TW") || name.contains("HK") || name.contains("MO") || name.contains("Hant"))) name = "zh_TW";
    if (name.startsWith("in")) name = "id";                    /* Indonesian's code of old */
    int i = languageOf(name);
    if (i < 0) i = languageOf(name.section('_', 0, 0));
    return i < 0 ? 0 : i;
}

QString TriShot::t(const QString &key) const
{
    for (int i = 0; i < int(sizeof(KEYS) / sizeof(KEYS[0])); ++i)
        if (key == QLatin1String(KEYS[i])) return QString::fromUtf8(LANGUAGES[m_language].words[i]);
    return key;
}

TriShot::TriShot(QObject *parent)
    : QObject(parent), m_invoke(new bb::system::InvokeManager(this)), m_enabled(true), m_vibrate(true), m_sound(false), m_ready(false), m_trouble(false),
      m_countdown(0), m_absent(0), m_waited(0), m_language(languageOfPhone())
{
    load();
    connect(&m_look, SIGNAL(timeout()), this, SLOT(look()));
    connect(&m_count, SIGNAL(timeout()), this, SLOT(count()));
    connect(QCoreApplication::instance(), SIGNAL(aboutToQuit()), this, SLOT(leave()));
    m_look.start(1000);
    if (m_enabled) startService();
    look();
}

QString TriShot::data(const char *name) const { return QDir::homePath() + "/" + name; }

void TriShot::load()
{
    QFile f(data("settings"));
    if (!f.open(QIODevice::ReadOnly)) return;
    foreach (const QString &line, QString::fromLatin1(f.readAll()).split('\n')) {
        if (line.startsWith("enabled=")) m_enabled = line.mid(8).toInt() != 0;
        if (line.startsWith("vibrate=")) m_vibrate = line.mid(8).toInt() != 0;
        if (line.startsWith("sound=")) m_sound = line.mid(6).toInt() != 0;
    }
}

void TriShot::store()
{
    const QString path = data("settings"), fresh = path + ".new";
    QFile f(fresh);
    if (f.open(QIODevice::WriteOnly)) {
        f.write(QString("enabled=%1\nvibrate=%2\nsound=%3\n").arg(int(m_enabled)).arg(int(m_vibrate)).arg(int(m_sound)).toLatin1());
        f.close();
        ::rename(QFile::encodeName(fresh).constData(), QFile::encodeName(path).constData());
    }
    emit settingsChanged();
}

void TriShot::setEnabled(bool on)
{
    if (on == m_enabled) return;
    m_enabled = on;
    m_absent = 0;
    store();
    if (on) startService();
    look();
}
void TriShot::setVibrate(bool on) { if (on != m_vibrate) { m_vibrate = on; store(); } }
void TriShot::setSound(bool on) { if (on != m_sound) { m_sound = on; store(); } }

void TriShot::startService()
{
    bb::system::InvokeRequest r;
    r.setTarget("trishot.bb10.headless");
    r.setAction("bb.action.OPEN");
    r.setMimeType("application/x-trishot");
    bb::system::InvokeTargetReply *reply = m_invoke->invoke(r);
    if (reply) connect(reply, SIGNAL(finished()), reply, SLOT(deleteLater()));
}

/* The log's end, for a letter to the developer: it has the phone's kind, the system's date and what went wrong; no places of fingers. */
void TriShot::copyLog()
{
    QFile f(data("log")), s(data("state"));
    QByteArray all;
    if (f.open(QIODevice::ReadOnly)) all = f.readAll().right(6000);
    if (s.open(QIODevice::ReadOnly)) all += "state: " + s.readAll().replace('\n', ' ');
    bb::system::Clipboard board;
    board.clear();
    board.insert("text/plain", "TriShot " + version().toLatin1() + "\n" + all);
}

void TriShot::openLink(const QString &url)
{
    bb::system::InvokeRequest r;
    r.setAction("bb.action.OPEN");
    r.setUri(QUrl(url));
    bb::system::InvokeTargetReply *reply = m_invoke->invoke(r);
    if (reply) connect(reply, SIGNAL(finished()), reply, SLOT(deleteLater()));
}

/* The part without a window has its file locked as long as it runs. */
bool TriShot::serviceRuns() const
{
    struct flock l;
    const int fd = ::open(QFile::encodeName(data("lock")).constData(), O_RDWR);
    if (fd < 0) return false;
    memset(&l, 0, sizeof(l));
    l.l_type = F_WRLCK;
    l.l_whence = SEEK_SET;
    const bool runs = ::fcntl(fd, F_GETLK, &l) == 0 && l.l_type != F_UNLCK;
    ::close(fd);
    return runs;
}

void TriShot::look()
{
    QString word, what, title, details;
    QFile f(data("state"));
    if (f.open(QIODevice::ReadOnly)) {
        const QStringList lines = QString::fromUtf8(f.readAll()).split('\n');
        word = lines.value(0);
        what = lines.value(1);
    }
    const bool runs = serviceRuns();
    bool ready = false, trouble = false;
    if (!m_enabled) {
        title = t("off");
        details = t("off_d");
    } else if (!runs) {
        if (++m_absent % 5 == 0) startService();
        title = t("starting");
        if (m_absent > 10) { details = t("starting_bad"); trouble = true; }
    } else if (word == "noroot") {
        title = t("noroot");
        details = t("noroot_d");
        trouble = true;
    } else if (word == "nostart") {
        title = t("nosys");
        details = what + "\n" + t("nosys_d");
        trouble = true;
    } else if (word == "ready" || word == "shot" || word == "failed") {
        ready = true;
        title = t("on");
        details = word == "shot" ? t("last").arg(QFileInfo(what).fileName()) : t(word == "failed" ? "lastfail" : "ready_d");
    } else {
        title = t("starting");
        if (m_waited > 40) { details = t("nosys_d"); trouble = true; }      /* whatever it is, not in silence */
    }
    m_waited = ready || !m_enabled ? 0 : m_waited + 1;
    if (runs) m_absent = 0;
    if (ready == m_ready && trouble == m_trouble && title == m_title && details == m_details) return;
    m_ready = ready;
    m_trouble = trouble;
    m_title = title;
    m_details = details;
    emit stateChanged();
}

void TriShot::shootSoon()
{
    if (m_countdown || !m_ready) return;
    m_countdown = 5;
    m_count.start(1000);
    emit stateChanged();
}

/* Out at once: Cascades, taken apart, was seen to wait for its own threads for ever; the dead window stayed, and the phone's installer refused a newer version for it. Everything is on the disk already. */
void TriShot::leave() { ::_exit(0); }

void TriShot::count()
{
    if (--m_countdown <= 0) {
        m_count.stop();
        m_countdown = 0;
        QFile f(data("shoot"));
        if (f.open(QIODevice::WriteOnly)) f.close();
    }
    emit stateChanged();
}
