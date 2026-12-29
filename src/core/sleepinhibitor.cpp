#include "core/sleepinhibitor.h"

#include "core/about.h"

#include <QtGlobal>

#if defined(Q_OS_WIN)
#include <windows.h>
#elif defined(Q_OS_LINUX)
#include <QDBusConnection>
#include <QDBusMessage>
#include <QDBusReply>
#include <QDBusUnixFileDescriptor>
#endif

namespace civ {

struct SleepInhibitor::Private
{
    bool active = false;
#ifdef Q_OS_LINUX
    QDBusUnixFileDescriptor lock; // systemd releases the lock when this is closed
#endif
};

SleepInhibitor::SleepInhibitor()
    : d(std::make_unique<Private>())
{
}

SleepInhibitor::~SleepInhibitor()
{
    release();
}

bool SleepInhibitor::acquire()
{
    if (d->active)
        return true;
#if defined(Q_OS_WIN)
    d->active = ::SetThreadExecutionState(ES_CONTINUOUS | ES_SYSTEM_REQUIRED) != 0;
#elif defined(Q_OS_LINUX)
    QDBusMessage call = QDBusMessage::createMethodCall(
        QStringLiteral("org.freedesktop.login1"), QStringLiteral("/org/freedesktop/login1"),
        QStringLiteral("org.freedesktop.login1.Manager"), QStringLiteral("Inhibit"));
    call << QStringLiteral("sleep:idle") << programName() << QStringLiteral("Recording")
         << QStringLiteral("block");
    const QDBusReply<QDBusUnixFileDescriptor> reply
        = QDBusConnection::systemBus().call(call, QDBus::Block, 2000);
    d->active = reply.isValid() && reply.value().isValid();
    if (d->active)
        d->lock = reply.value();
#endif
    return d->active;
}

void SleepInhibitor::release()
{
    if (!d->active)
        return;
#if defined(Q_OS_WIN)
    ::SetThreadExecutionState(ES_CONTINUOUS);
#elif defined(Q_OS_LINUX)
    d->lock = {};
#endif
    d->active = false;
}

} // namespace civ
