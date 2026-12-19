#include <QApplication>
#include <QFile>
#include <QGridLayout>
#include <QSocketNotifier>
#include <QThread>
#include <QVector>
#include <QWidget>
#include <cerrno>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fcntl.h>
#include <sys/ioctl.h>
#include <unistd.h>

#include "plotter.h"

class Sampler : public QThread {
    Q_OBJECT

signals:
    void sampleDone(uint32_t trigger_index, QVector<int32_t> data);

public:
    Sampler() { fd = open("/dev/sampler", O_RDWR); }

    void setSampleSize(uint32_t sample_size)
    {
        this->sampler_size = sample_size;
        if (ioctl(fd, 0, &sample_size) < 0) qCritical() << strerror(errno);
    }

    void setSampleRate(uint32_t sample_rate)
    {
        // TODO 可配置
        this->sample_rate = sample_rate;
    }

    void run()
    {
        while (true)
        {
            if (read(fd, buf, (sampler_size * 3 + 1) * sizeof(buf[0])) < 0)
                qCritical() << strerror(errno);
            emit sampleDone(
                buf[0], QVector<int32_t>(buf + 1, buf + 1 + sampler_size * 3));
            msleep(50);
        }
    }

    int fd;
    uint32_t sampler_size;
    double sample_rate;
    int32_t buf[32768 * 3 + 1];
};

class Oscilloscope : public QWidget {
    Q_OBJECT
public:
    Oscilloscope() : notifier(STDIN_FILENO, QSocketNotifier::Read, qApp)
    {
        setSampleRate(15e6);

        setLayout(&layout0);
        layout0.addWidget(&plotter);

        connect(&sampler, &Sampler::sampleDone, this,
                [&](uint32_t trigger_index, QVector<int32_t> data) {
                    plotter.plot(data, trigger_index);
                });
        sampler.setSampleSize(1024);
        sampler.start();

        connect(&notifier, &QSocketNotifier::activated, this,
                [&](QSocketDescriptor socket, QSocketNotifier::Type type) {
                    char buf[1024];
                    int n = read((int)socket, buf, sizeof(buf));
                    buf[n] = '\0';

                    bool ok;
                    double value =
                        QString::fromLocal8Bit(buf + 1, n - 1).toDouble(&ok);

                    if (!ok)
                    {
                        qCritical() << "Invalid value:" << buf;
                        return;
                    }

                    switch (buf[0])
                    {
                    case 'x': plotter.x0_pos = value; break;
                    case 'y': plotter.y0_pos = value; break;
                    case 't': plotter.t_per_div = value; break;
                    case 'v': plotter.v_per_div = value; break;
                    case 'p': plotter.pixel_per_div = value; break;
                    case 's': sampler.setSampleSize(value); break;
                    case 'r': setSampleRate(value); break;
                    default: qCritical() << "Unknown command :" << buf[0];
                    }
                });
    }

    void setSampleRate(double sample_rate)
    {
        sampler.setSampleRate(sample_rate);
        plotter.sample_rate = sample_rate;
    }

    Plotter plotter;
    QGridLayout layout0;
    Sampler sampler;
    QSocketNotifier notifier;
};

int main(int argc, char *argv[])
{
    QApplication app(argc, argv);
    Oscilloscope oscilloscope;
    oscilloscope.show();
    return app.exec();
}

#include "main.moc"