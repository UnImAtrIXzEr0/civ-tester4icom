#pragma once

#include <QByteArray>
#include <QString>

#include <cerrno>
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
    // Waits while the terminal buffer is full.
    bool write(QByteArray data)
    {
        while (!data.isEmpty()) {
            const auto n = ::write(m_fd, data, size_t(data.size()));
            if (n < 0 && errno != EAGAIN)
                return false;
            if (n > 0)
                data.remove(0, int(n));
            else
                ::usleep(200);
        }
        return true;
    }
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
