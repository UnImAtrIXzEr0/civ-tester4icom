#pragma once

#include <QByteArray>
#include <QString>

#include <cstdlib>
#include <fcntl.h>
#include <unistd.h>

// Pseudo terminal; stands in for a serial adapter in tests.
class Pty
{
public:
    Pty()
        : m_fd(::posix_openpt(O_RDWR | O_NOCTTY | O_NONBLOCK))
    {
        ::grantpt(m_fd);
        ::unlockpt(m_fd);
        m_path = QString::fromLocal8Bit(::ptsname(m_fd));
    }
    ~Pty() { close(); }

    QString path() const { return m_path; }
    int fd() const { return m_fd; }
    bool write(const QByteArray &data) { return ::write(m_fd, data, data.size()) == data.size(); }
    QByteArray read()
    {
        char buffer[4096];
        const auto n = ::read(m_fd, buffer, sizeof buffer);
        return n > 0 ? QByteArray(buffer, static_cast<int>(n)) : QByteArray();
    }
    void close()
    {
        if (m_fd >= 0)
            ::close(m_fd);
        m_fd = -1;
    }

private:
    int m_fd;
    QString m_path;
};
