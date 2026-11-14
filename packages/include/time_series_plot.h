//
// Programmer: Jan Mooiman
// Email     : jan.mooiman@outlook.com
//
//    PlotCFTS, plot CF compliant time series data from netCDF files
//    Copyright (C) 2026 Jan Mooiman
//
//    This program is free software: you can redistribute it and/or modify
//    it under the terms of the GNU General Public License as published by
//    the Free Software Foundation, either version 3 of the License, or
//    (at your option) any later version.
//
//    This program is distributed in the hope that it will be useful,
//    but WITHOUT ANY WARRANTY; without even the implied warranty of
//    MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
//    GNU General Public License for more details.
//
//    You should have received a copy of the GNU General Public License
//    along with this program.  If not, see <https://www.gnu.org/licenses/>.
//
//---------------------------------------------------------------
#ifndef TIME_SERIES_PLOT_H
#define TIME_SERIES_PLOT_H

#include <QtGui/QScreen>
#include <QtCore/QPointer>
#include <QtWidgets/QWidget>
#include "qcustomplot.h"
#include "cf_time_series.h"
#include "perf_timer.h"
#include "plotcfts_version.h"


class TSPlot : public QMainWindow
{
    Q_OBJECT

private slots:
    void axisLabelDoubleClick(QCPAxis* axis, QCPAxis::SelectablePart part);
    void legendDoubleClick(QCPLegend* legend, QCPAbstractLegendItem* item);
    void titleDoubleClick(QMouseEvent*);
    void selectionChanged();
    void mousePress();
    void mouseWheel();
    void contextMenuRequest(QPoint pos);
    void graphClicked(QCPAbstractPlottable *plottable, int dataIndex);
    void graphDoubleClicked(QCPAbstractPlottable *plottable, int dataIndex);
    void moveLegend();
    void contextMenuRescaleAxes();
    void contextMenuSaveAsPDF();
    void contextMenuRemoveSelectedGraph();

    void onMouseMove(QMouseEvent *);

public:
    TSPlot(QWidget *, QIcon, int);
    ~TSPlot();
    void add_to_plot(TSFILE *, QListWidget *, QListWidget *, QListWidget *, QComboBox *, QSpinBox *, QPushButton *);
    void add_data_to_plot();
    int get_active_plot_nr();
    void draw_plot(int, QString, QString);
    void draw_data(QVector<qreal>, QVector<qreal>);
    QWidget * get_parent();

private:
    void TimeSeriesGraph(int, int, int, int);
    QString set_yaxis_label(QString, QString, QString);
    QString get_yaxis_label(QString, QString);

    TSFILE * tsfile;
    QPointer<QCustomPlot> customPlot;
    QIcon icon;
    int current_plot;
    int has_focus;
    QPointer<QWidget> parent;
    QListWidget * lb_parameters;
    QListWidget * lb_locations;
    QListWidget * lb_times;
    QComboBox * cb_parloc;
    QSpinBox * sb_layer;
    QPushButton * pb_add_to_plot;
    QString tmp_label;
    QString m_yaxis_label;
    long _nr_y_axis_labels;
    long _nr_graphs;
    long _nr_max_ylabel;
    int plot_width;
    int plot_height;

    QMap<QString, int> _ylabel_dic;
};

#endif
