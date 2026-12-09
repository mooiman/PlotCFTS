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

#ifndef MAINWINDOW_H
#define MAINWINDOW_H

//#include <boost/lexical_cast.hpp>
//#include <boost/property_tree/ptree.hpp>
//#include <boost/property_tree/json_parser.hpp>

#include <QtCore/QString>
#include <QtCore/QFile>
#include <QtCore/QProcess>
#include <QtCore/QItemSelectionModel>
#include <QtCore/QFileInfo>
#include <QtCore/QModelIndex>
#include <QtCore/QStringList>

#include <QtGui/QAction>
#include <QtGui/QtGui>
#include <QtGui/QBrush>
#include <QtGui/QDesktopServices>
#include <QtGui/QIcon>
#include <QtGui/QDrag>
#include <QtGui/QDragEnterEvent>
#include <QtGui/QPaintDevice>
#include <QtGui/QStandardItem>
#include <QtGui/QStandardItemModel>

#include <QtWidgets/QAbstractButton>
#include <QtWidgets/QApplication>
#include <QtWidgets/QComboBox>
#include <QtWidgets/QFileDialog>
#include <QtWidgets/QGroupBox>
#include <QtWidgets/QHBoxLayout>
#include <QtWidgets/QInputDialog>
#include <QtWidgets/QLabel>
#include <QtWidgets/QListWidget>
#include <QtWidgets/QListWidgetItem>
#include <QtWidgets/QMainWindow>
#include <QtWidgets/QMenu>
#include <QtWidgets/QMenuBar>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QProgressBar>
#include <QtWidgets/QPushButton>
#include <QtWidgets/QSpacerItem>
#include <QtWidgets/QStatusBar>
#include <QtWidgets/QSpinBox>
#include <QtWidgets/QTableView>
#include <QtWidgets/QTableWidget>
#include <QtWidgets/QTableWidgetItem>

#include "cf_time_series.h"
#include "qcustomplot.h"
#include "time_series_plot.h"
#include "read_json.h"

#define    WAIT_MODE 1
#define NO_WAIT_MODE 0

class MainWindow : public QMainWindow
{
    Q_OBJECT

public:
    MainWindow(QDir, QDir);
    ~MainWindow();

protected:
    void dragEnterEvent(QDragEnterEvent *);
    void dropEvent(QDropEvent *);

public slots:
    void openFile(QFileInfo, FILE_TYPE);

private slots:
    void openFile();
    void closeFile();
    void ExportToCSV();
    void OpenPreSelection();
    void OpenPreSelection(TSFILE *, QFileInfo);
    void SavePreSelection();
    void about();
    void ShowUserManual();
    void close();
    void exit();
    void closeEvent(QCloseEvent *);

    void contextMenuFileListBox(const QPoint &);

    void lb_filenames_clicked(QListWidgetItem *);
    void lb_filenames_selection_changed();

    void lb_parameter_clicked(QListWidgetItem *);
    void lb_parameter_selection_changed();
    void lb_location_clicked(QListWidgetItem *);
    void lb_location_selection_changed();
    void lb_times_clicked(QListWidgetItem *);
    void lb_times_selection_changed();

    void plot_button_clicked();
    void plot_button_add_clicked();
    void cb_clicked(int);

    void destroyed();

private:
    void createActions();
    void createMenus();
    void createFilenameList();
    void createPLTList();
    void createParameterList();
    void createLocationList();
    void createTimeList();
    void createPlotButton();
    void createComboBox();
    void createDisplayMeta();
    void createStatusBar();


    void loadFile(const QString &fileName);
    void updateListBoxes(TSFILE *);
    void updateFileListBox(TSFILE *);
    void update_cb_add_to_plot(void);
    void DisplayFileName(char *, char *);
    char * get_basename(char *);
    int QT_SpawnProcess(int, char *, char **);

    struct _program_arguments * prg_arg;

    int nr_plot;
    int m_fil_index;
    bool m_pre_selection;

    TSPlot ** cplot;
    QCustomPlot * customPlot;
    TSFILE ** openedUgridFile;

//  QT Stuff
    QWidget * mainWidget;
    QProgressBar * pgBar;

    QComboBox * cb_par_loc;
    QSpinBox * sb_layer;
    QLabel * layerLabelPrefix;
    QLabel * layerLabelSuffix;

    QListWidget * lb_filenames;
    QListWidget * lb_parameters;
    QListWidget * lb_locations;
    QListWidget * lb_times;

//  Menubar item
    QMenu * fileMenu;
    QAction * openAct;
    QAction * closeAct;
    QAction * openPreSelect;
    QAction * savePreSelect;
    QAction * exitAct;

    QMenu * exportMenu;
    QAction * ecsvAct;
    
    QMenu * helpMenu;
    QAction * aboutAct;
    QAction * showUserManualAct;

//  Groupboxes
    QGroupBox   * gb_filenames;
    QGroupBox   * gb_parameters;
    QGroupBox   * gb_locations;
    QGroupBox   * gb_times;
    QGroupBox   * gb_plotting;

//  Push buttons
    QPushButton * pb_plot;
    QPushButton * pb_add_to_plot;
    QComboBox * cb_add_to_plot;
    QLabel * cb_add_to_plot_prefix;

// Layouts
    QString selectedFilter;
    QVBoxLayout * showFilenameLayout;
    QGridLayout * showMetaLayout;
    QHBoxLayout * showPLTLayout;
    QHBoxLayout * showPlotLayout;
    QHBoxLayout * showComboBoxLayout;
    QHBoxLayout * cb_layout;
    QHBoxLayout * cb_group;

// Global attributes data
    QTableView * table;
    QStandardItemModel * table_model;
};

#endif
