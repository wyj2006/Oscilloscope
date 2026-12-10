// tear-test — 用来肉眼判断 Qt 是否撕裂的测试程序
//
// 原理：整屏是一组快速横向滚动的竖条纹，再叠加两根不同速度的竖条
//       （青色慢、黄色快）和一个 fps 显示。
//   - 不撕裂：所有竖线都是笔直的，条纹连续平移；
//   - 撕裂：某一行开始内容整体横向错位，竖条会“折”一下，
//           因为扫描输出和新旧帧的写入不是同一个时间点。
//
// 用法：
//   QT_QPA_PLATFORM=linuxfb QT_QPA_FB_DRM=1 ./teartest   # DRM 双缓冲
//   QT_QPA_PLATFORM=linuxfb ./teartest                   # fbdev 单缓冲（需
//   /dev/fb0） 环境变量 TEAR_MS=16 可限制刷新间隔（默认 0 = 全速） 按键：Esc/Q
//   退出，空格暂停，↑↓ 调整滚动速度

#include <QApplication>
#include <QDebug>
#include <QElapsedTimer>
#include <QFile>
#include <QImage>
#include <QKeyEvent>
#include <QPainter>
#include <QScreen>
#include <QString>
#include <QTimer>
#include <QWidget>

class TearTest : public QWidget {
public:
    explicit TearTest(QWidget *parent = nullptr) : QWidget(parent)
    {
        m_clock.start();
        m_intervalMs = qEnvironmentVariableIsSet("TEAR_MS") ?
                           qEnvironmentVariableIntValue("TEAR_MS") :
                           0;
    }

protected:
    void showEvent(QShowEvent *e) override
    {
        QWidget::showEvent(e);
        buildPattern();
        connect(&m_timer, &QTimer::timeout, this, &TearTest::tick);
        m_timer.setTimerType(Qt::PreciseTimer);
        m_timer.start(m_intervalMs);

        qInfo().nospace() << "tear-test: platform="
                          << QGuiApplication::platformName()
                          << " size=" << width() << "x" << height()
                          << " interval=" << m_intervalMs << "ms";
    }

    void resizeEvent(QResizeEvent *e) override
    {
        QWidget::resizeEvent(e);
        buildPattern();
    }

    void keyPressEvent(QKeyEvent *e) override
    {
        switch (e->key())
        {
        case Qt::Key_Escape:
        case Qt::Key_Q: close(); break;
        case Qt::Key_Space: m_paused = !m_paused; break;
        case Qt::Key_Up: m_speed = qMin(m_speed + 2, 64); break;
        case Qt::Key_Down: m_speed = qMax(m_speed - 2, 0); break;
        default: QWidget::keyPressEvent(e);
        }
    }

    void paintEvent(QPaintEvent *) override
    {
        QPainter p(this);

        // 整屏滚动条纹：一次 drawImage，源矩形按 offset 横移
        p.drawImage(QRectF(0, 0, width(), height()), m_pattern,
                    QRectF(m_offset, 0, width(), height()));

        // 两根速度不同的竖条：撕裂时会被“折”断
        p.fillRect(QRect(m_barSlow - 120, 0, 60, height()),
                   QColor(0, 200, 255));
        p.fillRect(QRect(m_barFast - 120, 0, 60, height()),
                   QColor(255, 220, 0));

        p.setPen(Qt::white);
        p.drawText(12, 26,
                   QStringLiteral("%1  %2x%3  %4 fps  speed=%5%6")
                       .arg(QGuiApplication::platformName())
                       .arg(width())
                       .arg(height())
                       .arg(m_fps, 0, 'f', 1)
                       .arg(m_speed)
                       .arg(m_paused ? QStringLiteral("  PAUSED") : QString()));
    }

private:
    void buildPattern()
    {
        const QSize s = size();
        if (s.isEmpty()) return;

        m_period = 32;
        m_pattern =
            QImage(s.width() + m_period, s.height(), QImage::Format_RGB32);
        m_pattern.fill(Qt::black);

        QPainter p(&m_pattern);
        p.setPen(Qt::NoPen);
        for (int x = 0, n = 0; x < m_pattern.width(); x += m_period, ++n)
        {
            // 每 8 个周期插一条红线，方便数条纹走了多远
            const QColor c =
                (n % 8 == 0) ? QColor(220, 40, 40) : QColor(235, 235, 235);
            p.fillRect(QRect(x, 0, m_period / 2, s.height()), c);
        }
        p.end();

        m_offset = 0;
    }

    void tick()
    {
        if (m_paused) return;

        m_offset += m_speed;
        if (m_offset >= m_period) m_offset %= m_period;

        m_barSlow = (m_barSlow + 6) % (width() + 120);
        m_barFast = (m_barFast + 13) % (width() + 120);
        ++m_frames;

        update();

        if (m_clock.elapsed() >= 1000)
        {
            m_fps = m_frames * 1000.0 / double(m_clock.elapsed());
            m_frames = 0;
            m_clock.restart();
        }
    }

    QImage m_pattern;
    QTimer m_timer;
    QElapsedTimer m_clock;
    int m_period = 32;
    int m_offset = 0;
    int m_speed = 8;
    int m_barSlow = 0;
    int m_barFast = 0;
    int m_intervalMs = 0;
    bool m_paused = false;
    qint64 m_frames = 0;
    double m_fps = 0.0;
};

int main(int argc, char *argv[])
{
    if (qEnvironmentVariableIsEmpty("QT_QPA_PLATFORM"))
        qputenv("QT_QPA_PLATFORM", "linuxfb");
    if (qEnvironmentVariableIsEmpty("QT_QPA_FB_DRM")
        && QFile::exists(QStringLiteral("/dev/dri/card0")))
        qputenv("QT_QPA_FB_DRM", "1");

    QApplication app(argc, argv);
    TearTest w;
    w.show();
    return app.exec();
}