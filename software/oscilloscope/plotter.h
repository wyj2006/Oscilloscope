#pragma once

#include <QPaintEvent>
#include <QVector>
#include <QWidget>
#include <cstdint>

class Plotter : public QWidget {
public:
    Plotter();
    void plot(QVector<int32_t> data, uint32_t trigger_index);
    void paintEvent(QPaintEvent *event);

    QVector<int32_t> data;
    uint32_t trigger_index;
    double x0_pos, y0_pos;
    double t_per_div, v_per_div;
    double pixel_per_div;
    double sample_rate;
};