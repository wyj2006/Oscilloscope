#include <QPainter>
#include <QVector>
#include <cstdint>

#include "plotter.h"

Plotter::Plotter()
{
    x0_pos = 853;
    y0_pos = 4068;
    trigger_index = 0;
    pixel_per_div = 100;
    t_per_div = 1.6e-5;
    v_per_div = 428;
}

void Plotter::plot(QVector<int32_t> data, uint32_t trigger_index)
{
    this->data = data;
    this->trigger_index = trigger_index;
    update();
}

void Plotter::paintEvent(QPaintEvent *event)
{
    Q_UNUSED(event);

    QPainter painter(this);
    painter.setPen(Qt::black);

    double t_per_pixel = t_per_div / pixel_per_div;
    double v_per_pixel = v_per_div / pixel_per_div;
    double dt = 1 / sample_rate;

    QPolygonF polygon;

    for (int i = 0; i < data.size(); i++)
        polygon << QPointF(
            x0_pos + ((double)i - (double)trigger_index) * dt / t_per_pixel,
            y0_pos - data[i] / v_per_pixel);

    painter.drawPolyline(polygon);
}