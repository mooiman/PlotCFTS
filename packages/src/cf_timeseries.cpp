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
#include <iostream>
#include <fstream>
#include <iomanip>

#include <QtCore/QDateTime>
#include <QtCore/QDate>
#include <QtCore/QFileInfo>
#include <QtCore/QTime>
#include <QtCore/QStringConverter>
#include <QtCore/qdebug.h>

#include <QtWidgets/QApplication>
#include <QtWidgets/QMessageBox>
#include <QtWidgets/QProgressBar>

#include <QtGui/QIcon>

#include <string.h>
#include <stdio.h>
#if defined(WIN32) || defined(WIN64)
#  include <direct.h>
#else
#  include <unistd.h>
#endif

#if defined(WIN32) || defined(WIN64)
#  define strdup _strdup
#  define strcat strcat_s
#  define getcwd _getcwd
#  define FILE_NAME_MAX _MAX_PATH
#else
#  define FILE_NAME_MAX FILENAME_MAX
#endif

#include "cf_time_series.h"
#include "netcdf.h"
#include "perf_timer.h"

TSFILE::TSFILE(QFileInfo filename, FILE_TYPE ftype)
    : fname(filename),
      type(ftype),
      meta(nullptr),
      global_attributes(nullptr),
      m_param(nullptr),
      datetime_ntimes(0),
      RefDate(nullptr),
      location_name(nullptr),
      parameter(nullptr),
      tsfilefilename(nullptr),
      par_loc(nullptr),
      m_time_var_name(nullptr),
      name_len(0),
      m_nr_par_loc(0),
      m_nr_parameters(0),
      m_nr_locations(0),
      m_pre_selection(false),
      m_cb_parloc_index(-1),
      m_ncid(-1)
{
    const QByteArray path = fname.absoluteFilePath().toUtf8();
    tsfilefilename = strdup(path.constData());
}

TSFILE::~TSFILE()
{
    // NetCDF handles are normally closed by read()/get_time_series(). Keep
    // the destructor safe if an earlier error path left one open.
    if (m_ncid >= 0)
    {
        nc_close(m_ncid);
        m_ncid = -1;
    }

    free(tsfilefilename);
    tsfilefilename = nullptr;
    free(m_time_var_name);
    m_time_var_name = nullptr;
    delete RefDate;
    RefDate = nullptr;

    if (global_attributes != nullptr)
    {
        if (global_attributes->attribute != nullptr)
        {
            for (int i = 0; i < global_attributes->count; ++i)
            {
                _global_attribute* attribute = global_attributes->attribute[i];
                if (attribute == nullptr) continue;
                free(attribute->name);
                free(attribute->cvalue);
                free(attribute->ivalue);
                free(attribute->rvalue);
                free(attribute->dvalue);
                if (attribute->svalue != nullptr)
                {
                    for (int j = 0; j < attribute->length; ++j)
                        free(attribute->svalue[j]);
                    free(attribute->svalue);
                }
                free(attribute);
            }
            free(global_attributes->attribute);
        }
        free(global_attributes);
        global_attributes = nullptr;
    }

    if (par_loc != nullptr)
    {
        for (long i = 0; i < m_nr_par_loc; ++i)
        {
            _par_loc* group = par_loc[i];
            if (group == nullptr) continue;
            free(group->location_var_name);
            free(group->location_long_name);
            free(group->location_dim_name);

            if (group->parameter != nullptr)
            {
                for (long j = 0; j < group->nr_parameters; ++j)
                {
                    _parameter* item = group->parameter[j];
                    if (item == nullptr) continue;
                    if (item->dim_name != nullptr)
                    {
                        for (long k = 0; k < item->ndim; ++k)
                            free(item->dim_name[k]);
                    }
                    free(item->dim_name);
                    free(item->dim_id);
                    free(item->dim_val);
                    free(item->name);
                    free(item->unit);
                    free(item->comment);
                    free(item);
                }
                free(group->parameter);
            }

            if (group->location != nullptr)
            {
                for (long j = 0; j < group->nr_locations; ++j)
                {
                    _location* item = group->location[j];
                    if (item == nullptr) continue;
                    delete item->name;
                    item->name = nullptr;
                    free(item);
                }
                free(group->location);
            }
            free(group);
        }
        free(par_loc);
        par_loc = nullptr;
    }

    m_times.qdt_time.clear();
    m_times.times.clear();
    m_times.pre_selected.clear();
}

long TSFILE::read(QProgressBar * pgBar)
{
    START_TIMERN(read);

    int status;

    pgBar->show();
    pgBar->setValue(0);
    START_TIMER(nc_open);
    status = nc_open(this->tsfilefilename, NC_NOWRITE, &this->m_ncid);
    STOP_TIMER(nc_open);
    if (status != NC_NOERR)
    {
        m_ncid = -1;
        QMessageBox::warning(NULL, QString(getprogramstring_plotcfts()) + " - Warning", QObject::tr("Cannot open file: %1").arg(this->fname.absoluteFilePath()));
        return 1;
    }
    pgBar->setValue(100);

    START_TIMER(read_times);
    this->read_times(pgBar, 100, 600);
    STOP_TIMER(read_times);
    pgBar->setValue(600);
    if (m_time_var_name == nullptr)
    {
        QMessageBox::warning(NULL, QString(getprogramstring_plotcfts()) + " - Warning",
            QString("No valid one-dimensional time coordinate found in file:\n%1.").arg(this->fname.absoluteFilePath()));
        nc_close(this->m_ncid);
        this->m_ncid = -1;
        pgBar->hide();
        STOP_TIMER(read);
        return 1;
    }

    START_TIMER(read_global_attributes);
    this->read_global_attributes();
    STOP_TIMER(read_global_attributes);

    pgBar->setValue(700);
    if (this->type == HISTORY) {
        // read a history file
        START_TIMER(read_locations);
        status = this->read_locations();
        if (status != 0)
        {
            nc_close(this->m_ncid);
            this->m_ncid = -1;
            pgBar->hide();
            return status;
        }
        STOP_TIMER(read_locations);

        pgBar->setValue(800);
        START_TIMER(read_parameters);
        this->read_parameters();
        STOP_TIMER(read_parameters);
        pgBar->setValue(900);
    }
    else
    {
        QMessageBox::warning(NULL, QString(getprogramstring_plotcfts()) + " - Warning", QObject::tr("Only HISTORY is yet supported"));
    }
    status = nc_close(this->m_ncid);

    if (status != NC_NOERR) {
        // handle_error(status);
    }
    STOP_TIMER(read);
    return 0;
}

void TSFILE::read_times(QProgressBar * pgBar, long pgBar_start, long pgBar_end)
{
    // Look for variable with unit like: "seconds since 2017-02-25 15:26:00"
    int ndims, nvars, natts, nunlimited;
    int status;
    char * var_name;
    int dimids;
    int nr_time_series = 0;
    double fraction;
    double dt = 0.0;

    pgBar->setValue(pgBar_start);

    // Reset state so a reread cannot accidentally reuse an old time axis.
    free(m_time_var_name);
    m_time_var_name = nullptr;
    datetime_ntimes = 0;
    m_times.times.clear();
    m_times.qdt_time.clear();
    m_times.pre_selected.clear();
    delete RefDate;
    RefDate = nullptr;

    // look for time variable
    std::string time_unit_string;
    std::string time_std_name;
    int time_var = -1;
    QStringList date_time;

    status = nc_inq(this->m_ncid, &ndims, &nvars, &natts, &nunlimited);
    if (status != NC_NOERR)
        return;
    for (long i_var = 0; i_var < nvars; ++i_var)
    {
        status = get_unit_for_variable(m_ncid, i_var, &time_unit_string);
        if (status == 0 && time_unit_string.find("since") != -1)
        {
            //janm QString units = QString::fromStdString(time_unit_string).replace("T", " ");  // "seconds since 1970-01-01T00:00:00" changed into "seconds since 1970-01-01 00:00:00"
            //janm date_time = units.split(" ");
            //janm if (date_time.at(1).toUtf8() == "since")
            const QString units = QString::fromStdString(time_unit_string).replace("T", " ").simplified();
            date_time = units.split(' ', Qt::SkipEmptyParts);
            if (date_time.size() == 3 && date_time.at(1) == "since")
                date_time << "00:00:00";
            if (date_time.size() >= 4 && date_time.at(1) == "since")
            {
                time_var = i_var;
            }
            status = get_attribute(m_ncid, i_var, std::string("standard_name"), &time_std_name);
            if (status == 0 && time_std_name == "time")
            {
                time_var = i_var;
                break;
            }
        }
    }

    if (time_var < 0 || date_time.size() < 4)
    {
        m_time_var_name = nullptr;
        return;
    }

    var_name = (char *)malloc(sizeof(char) * (NC_MAX_NAME + 1));

    // The time coordinate has been identified; retrieve its metadata.
    // now it is the time variable, can only be detected by the "seconds since 1970-01-01T00:00:00" character string
    // retrieve the long_name, standard_name -> var_name for the xaxis label
    std::string label;
    status = nc_inq_var(this->m_ncid, time_var, var_name, NULL, &ndims, &dimids, &natts);
    if (status != NC_NOERR || ndims != 1)
    {
        free(var_name);
        m_time_var_name = nullptr;
        return;
    }
    status = get_attribute(this->m_ncid, time_var, std::string("long_name"), &label);
    if (status == NC_NOERR)
    {
        this->xaxis_label = QString::fromStdString(label);
    }
    else
    {
        this->xaxis_label = QString(var_name);
    }

    // retrieve the time series
    nr_time_series += 1;
    if (nr_time_series > 1)
    {
        QMessageBox::warning(NULL, QString(getprogramstring_plotcfts()) + " - Warning", QObject::tr("Support of just one time series, only the first one will be supported.\nPlease mail to jan.mooiman@deltares.nl"));
    }
    free(m_time_var_name);
    m_time_var_name = strdup(var_name);
    status = nc_inq_dimlen(this->m_ncid, dimids, &datetime_ntimes);
    if (status != NC_NOERR)
    {
        free(var_name);
        free(m_time_var_name);
        m_time_var_name = nullptr;
        return;
    }
    // ex. date_time = "seconds since 2017-02-25 15:26:00"   year, yr, day, d, hour, hr, h, minute, min, second, sec, s and all plural forms
    datetime_units = date_time.at(0);

    //janm QStringList tmp_date = date_time.at(2).split("-");
    //janm QDate date(tmp_date.at(0).toInt(), tmp_date.at(1).toInt(), tmp_date.at(2).toInt());
    //janm QStringList tmp_time = date_time.at(3).split(":");
    //janm QTime time(tmp_time.at(0).toInt(), tmp_time.at(1).toInt(), 0);  // omit  the seconds
    //janm time = time.addMSecs(int(1000. * tmp_time.at(2).toDouble()));  // add the seconds in milliseconds
    //janm QStringList time_zone{ 2 };  // hours and minutes
    //janm if (date_time.size() <= 4)
    //janm {
    //janm     time_zone << "0";  // hours
    //janm     time_zone << "0";  // minutes
    //janm }
    //janm else
    //janm {
    //janm     time_zone = date_time.at(4).split(":"); 
    //janm }
    //janm int msec = 1000. * 3600. * time_zone.at(0).toDouble();
    //janm if (time_zone.size() >= 2)
    //janm {
    //janm     if (msec > 0) { msec += 1000. * 60.0 * time_zone.at(1).toDouble(); }
    //janm     if (msec < 0) { msec -= 1000. * 60.0 * time_zone.at(1).toDouble(); }
    //janm }
    //janm time = time.addMSecs(msec);
    //janm QTimeZone utcZone = QTimeZone::utc();  // Creates a QTimeZone for UTC
    //janm this->RefDate = new QDateTime(date, time, utcZone);

    const QStringList tmp_date = date_time.at(2).split('-');
    const QStringList tmp_time = date_time.at(3).split(':');
    if (tmp_date.size() != 3 || tmp_time.size() < 3)
    {
        free(var_name);
        free(m_time_var_name);
        m_time_var_name = nullptr;
        return;
    }
    const QDate date(tmp_date.at(0).toInt(), tmp_date.at(1).toInt(), tmp_date.at(2).toInt());
    QTime time(tmp_time.at(0).toInt(), tmp_time.at(1).toInt(), 0);
    time = time.addMSecs(qRound(1000.0 * tmp_time.at(2).toDouble()));
    int offsetMinutes = 0;
    if (date_time.size() > 4)
    {
        const QString zone = date_time.at(4).trimmed();
        if (zone.size() >= 3)
        {
            const int sign = zone.startsWith('-') ? -1 : 1;
            const QStringList parts = zone.mid(1).split(':');
            bool hoursOk = false;
            const int hours = parts.value(0).toInt(&hoursOk);
            bool minutesOk = true;
            const int minutes = parts.size() > 1 ? parts.value(1).toInt(&minutesOk) : 0;
            if (hoursOk && minutesOk)
                offsetMinutes = sign * (hours * 60 + minutes);
        }
    }
    // CF reference timestamps with an explicit offset are local clock times.
    // Convert the complete date-time to UTC; doing this on QTime alone would
    // lose a day when the offset crosses midnight.
    if (!date.isValid() || !time.isValid())
    {
        free(var_name);
        free(m_time_var_name);
        m_time_var_name = nullptr;
        return;
    }
    QTimeZone utcZone = QTimeZone::utc();
    QDateTime referenceDateTime(date, time, utcZone);
    referenceDateTime = referenceDateTime.addSecs(-offsetMinutes * 60);
    delete this->RefDate;
    this->RefDate = new QDateTime(referenceDateTime);
#if defined(DEBUG)
    QString janm1 = this->RefDate->toString("yyyy-MM-dd hh:mm:ss.z");
    QString janm2 = this->RefDate->toUTC().toString("yyyy-MM-dd hh:mm:ss.z");
#endif
#if 0
    START_TIMERN(m_times.times C);
    double * times_c = (double *)malloc(sizeof(double)*datetime_ntimes);
    status = nc_get_var_double(this->m_ncid, time_var, times_c);
    m_times.times.clear();  // needed for reread
    for (int i = 0; i < datetime_ntimes; i++)
    {
        m_times.times.push_back(times_c[i]);
        m_times.pre_selected.push_back(0);  // not pre selected
    }
    free(times_c);
    times_c = nullptr;
    STOP_TIMER(m_times.times C);
#else
    START_TIMERN(m_times.times C++);
    m_times.times.resize(datetime_ntimes);
    m_times.qdt_time.resize(datetime_ntimes);
    m_times.pre_selected.resize(datetime_ntimes);
    status = nc_get_var_double(this->m_ncid, time_var, m_times.times.data());
    STOP_TIMER(m_times.times C++);
    if (status != NC_NOERR)
    {
        free(var_name);
        free(m_time_var_name);
        m_time_var_name = nullptr;
        return;
    }
#endif

    if (datetime_ntimes >= 2)
    {
        dt = m_times.times[1] - m_times.times[0];
        if (floor(m_times.times[0]) - m_times.times[0] != 0.0) { dt += 0.1; }  // if true then there is a mantisse
    }
    fraction = double(pgBar_start);
    pgBar->setValue(int(fraction));

    if (datetime_units.contains("sec") ||
        datetime_units.trimmed() == "s")  // seconds, second, sec, s
    {
        this->xaxis_unit = QString("sec");
    }
    else if (datetime_units.contains("min"))  // minutes, minute, min
    {
        this->xaxis_unit = QString("min");
    }
    else if (datetime_units.contains("h"))  // hours, hour, hrs, hr, h
    {
        this->xaxis_unit = QString("hour");
    }
    else if (datetime_units.contains("d"))  // days, day, d
    {
        this->xaxis_unit = QString("day");
    }
    START_TIMER(Convert times);
    if (datetime_units.contains("sec") ||
        datetime_units.trimmed() == "s")  // seconds, second, sec, s
    {
        if (floor(dt) - dt != 0.0)
        {
            for (int j = 0; j < datetime_ntimes; j++)
            {
                m_times.qdt_time[j] = this->RefDate->addMSecs(1000. * m_times.times[j]);  // milli seconds as smallest time unit
                if (j % std::max<size_t>(1, datetime_ntimes / 100) == 0)
                {
                    fraction = double(pgBar_start) + double(j) / double(datetime_ntimes) * (double(pgBar_end) - double(pgBar_start));
                    pgBar->setValue(int(fraction));
                }
            }
        }
        else
        {
            for (int j = 0; j < datetime_ntimes; j++)
            {
                m_times.qdt_time[j] = this->RefDate->addSecs(m_times.times[j]);  // seconds as smallest time unit
                if (j % std::max<size_t>(1, datetime_ntimes / 100) == 0)
                {
                    fraction = double(pgBar_start) + double(j) / double(datetime_ntimes) * (double(pgBar_end) - double(pgBar_start));
                    pgBar->setValue(int(fraction));
                }
            }
        }
    }
    else if (datetime_units.contains("min"))  // minutes, minute, min
    {
        for (int j = 0; j < datetime_ntimes; j++)
        {
            m_times.times[j] = m_times.times[j] * 60.0;
            m_times.qdt_time[j] = this->RefDate->addSecs(m_times.times[j]);
            if (j % std::max<size_t>(1, datetime_ntimes / 100) == 0)
            {
                fraction = double(pgBar_start) + double(j) / double(datetime_ntimes) * (double(pgBar_end) - double(pgBar_start));
                pgBar->setValue(int(fraction));
            }
        }
    }
    else if (datetime_units.contains("h"))  // hours, hour, hrs, hr, h
    {
        for (int j = 0; j < datetime_ntimes; j++)
        {
            m_times.times[j] = m_times.times[j] * 3600.0;
            m_times.qdt_time[j] = this->RefDate->addSecs(m_times.times[j]);
            if (j % std::max<size_t>(1, datetime_ntimes / 100) == 0)
            {
                fraction = double(pgBar_start) + double(j) / double(datetime_ntimes) * (double(pgBar_end) - double(pgBar_start));
                pgBar->setValue(int(fraction));
            }
        }
    }
    else if (datetime_units.contains("d"))  // days, day, d
    {
        for (int j = 0; j < datetime_ntimes; j++)
        {
            m_times.times[j] = m_times.times[j] * 24.0 * 3600.0;
            m_times.qdt_time[j] = this->RefDate->addSecs(m_times.times[j]);
            if (j % std::max<size_t>(1, datetime_ntimes / 100) == 0)
            {
                fraction = double(pgBar_start) + double(j) / double(datetime_ntimes) * (double(pgBar_end) - double(pgBar_start));
                pgBar->setValue(int(fraction));
            }
        }
    }
    // times[j] is now defined in seconds
    free(var_name); var_name = NULL;
    pgBar->setValue(pgBar_end);
    STOP_TIMER(Convert times);
}

long TSFILE::get_count_times()
{
    return (long) this->datetime_ntimes;
}
_time_series TSFILE::get_times()
{
    return this->m_times;
}
void TSFILE::put_times(_time_series times)
{
    this->m_times = times;
    return;
}

QDateTime * TSFILE::get_reference_date()
{
    return this->RefDate;
}
QList<QDateTime> TSFILE::get_qdt_times()  // qdt: Qt Date Time
{
    return this->m_times.qdt_time;
}


QString TSFILE::get_xaxis_label(void)
{
    return this->xaxis_label.trimmed() + " [" + this->xaxis_unit.trimmed() + " UTC]";
}
void TSFILE::read_parameters()
{
    // Read the parameters with dimension nr_times only (that is a time series without location, so model wide) This is a special case!
    // Read the parameters with coordinate as defined by the variables with attribute timeseries_id
    int ndims, nvars, natts, nunlimited;
    int status;
    size_t length;
    char * dim_name;
    char * var_name;

    long i_par_loc = -1;
    long i_param = -1;

    if (this->m_time_var_name == NULL)
    {
        return;
    }

    m_nr_parameters = -1;

    var_name = (char *)malloc(sizeof(char) * (NC_MAX_NAME + 1));
    dim_name = (char *)malloc(sizeof(char) * (NC_MAX_NAME + 1));

    status = nc_inq(this->m_ncid, &ndims, &nvars, &natts, &nunlimited);
    if (status != NC_NOERR)
    {
        free(dim_name);
        free(var_name);
        return;
    }
    for (long i_var = 0; i_var < nvars; i_var++)
    {
        std::vector<size_t> par_dim;
        std::vector<int> par_dim_ids;

        length = (size_t) -1;
        i_par_loc = -1;
        status = nc_inq_var(this->m_ncid, i_var, var_name, NULL, &ndims, NULL, &natts);
        if (status != NC_NOERR || ndims < 0)
            continue;
        par_dim.resize(static_cast<size_t>(ndims));
        par_dim_ids.resize(static_cast<size_t>(ndims));
        status = nc_inq_vardimid(this->m_ncid, i_var, par_dim_ids.data());
        if (status != NC_NOERR)
            continue;

        // check on the time dimension
        bool is_time_series = false;
        for (int i = 0; i < ndims; i++)
        {
            status = nc_inq_dim(this->m_ncid, par_dim_ids[i], dim_name, &par_dim[i]);
            if (!strcmp(this->m_time_var_name, dim_name))
            {
                is_time_series = true;
                break;
            }
        }
        if (!is_time_series)
        {
            //there is no time-dimension, so this variable is not a time series
            continue;
        }

        std::string coord;
        status = get_attribute(this->m_ncid, i_var, std::string("coordinates"), &coord);

        if (status != NC_NOERR)
        {
            // Look for variables with (time, location) dimension, 
            // the location is determined by the cf_role="timeseries_id"
            int var_found = 0;
            for (int i = 0; i < ndims; i++)
            {
                status = nc_inq_dim(this->m_ncid, par_dim_ids[i], dim_name, &par_dim[i]);
                if (!strcmp(dim_name, this->m_time_var_name))
                {
                    var_found += 1;
                }
                for (int j = 0; j < m_nr_par_loc; j++)
                {
                    if (!strcmp(dim_name, this->par_loc[j]->location_dim_name))
                    {
                        coord = this->par_loc[j]->location_var_name;
                        var_found += 1;
                    }
                }
                status = -1;
                if (var_found == 2)
                { 
                    status = NC_NOERR;
                }
            }
        }
        if (status == NC_NOERR)
        {
            for (int i = 0; i < m_nr_par_loc; i++)
            {
                std::string crd(this->par_loc[i]->location_var_name);
                if (coord.find(crd) != -1)
                {
                    i_par_loc = i;
                    i_param = this->par_loc[i_par_loc]->nr_parameters;
                    this->par_loc[i_par_loc]->nr_parameters += 1;
                    m_nr_parameters = this->par_loc[i_par_loc]->nr_parameters;
                    break;
                }
            }
            if (i_par_loc == -1 ||  i_param == -1)
            {
                continue;
            }

            // add this parameter
            status = nc_inq_var(this->m_ncid, i_var, var_name, NULL, &ndims, NULL, &natts);
            this->par_loc[i_par_loc]->ndim = ndims;
            m_nr_parameters = this->par_loc[i_par_loc]->nr_parameters;
            ensure_capacity_parameters(i_par_loc, ndims);

            this->par_loc[i_par_loc]->parameter[i_param]->ndim = ndims;
            for (long j = 0; j < ndims; j++)
            {
                status = nc_inq_dim(this->m_ncid, par_dim_ids[j], dim_name, &par_dim[j]);
                this->par_loc[i_par_loc]->parameter[i_param]->dim_id[j] = par_dim_ids[j];
                this->par_loc[i_par_loc]->parameter[i_param]->dim_val[j] = (long)par_dim[j];
                this->par_loc[i_par_loc]->parameter[i_param]->dim_name[j] = strdup(dim_name);
            }

            std::string parameter_name;
            status = get_name_for_variable(this->m_ncid, i_var, &parameter_name);
            m_yaxis_label = QString(var_name);
            this->par_loc[i_par_loc]->parameter[i_param]->name = strdup(parameter_name.c_str());

            std::string unit_name;
            status = get_unit_for_variable(this->m_ncid, i_var, &unit_name);
            this->par_loc[i_par_loc]->parameter[i_param]->unit = strdup(unit_name.c_str());

            std::string comment;
            status = get_comment_for_variable(this->m_ncid, i_var, &comment);
            this->par_loc[i_par_loc]->parameter[i_param]->comment = strdup(comment.c_str());
        }
        else
        {
            // no coordinates attribute found, so search for variables with only the time-dimension and add the variable to the parameter list for location "Model wide"
            status = nc_inq_var(this->m_ncid, i_var, var_name, NULL, &ndims, NULL, &natts);
            status = nc_inq_dim(this->m_ncid, par_dim_ids[0], dim_name, &par_dim[0]);  // just one dimension, so index == 0
            if (ndims == 1 && !strcmp(m_time_var_name, dim_name)) // The dimension is the 'time' dimension
            {
                for (int i = 0; i < m_nr_par_loc; i++)
                {
                    char * crd = strdup(this->par_loc[i]->location_var_name);
                    if (strstr("model_wide", (const char *)crd))
                    {
                        i_par_loc = i;
                        i_param = this->par_loc[i_par_loc]->nr_parameters;
                        this->par_loc[i_par_loc]->nr_parameters += 1;
                        m_nr_parameters = this->par_loc[i_par_loc]->nr_parameters;
                        free(crd);
                        break;
                    }
                    free(crd);
                }
                if (i_par_loc == -1 || i_param == -1)
                {
                    continue;
                }
                // add this variable to the parameter list
                this->par_loc[i_par_loc]->ndim = ndims;
                ensure_capacity_parameters(i_par_loc, ndims);

                this->par_loc[i_par_loc]->parameter[i_param]->ndim = ndims;
                this->par_loc[i_par_loc]->parameter[i_param]->dim_id[0] = par_dim_ids[0];
                this->par_loc[i_par_loc]->parameter[i_param]->dim_val[0] = (long)par_dim[0];
                this->par_loc[i_par_loc]->parameter[i_param]->dim_name[0] = strdup(dim_name);

                // because the coordinates attribute was not found; try long_name else use var_name
                std::string parameter_name;
                status = get_name_for_variable(this->m_ncid, i_var, &parameter_name);
                m_yaxis_label = QString(var_name);
                this->par_loc[i_par_loc]->parameter[i_param]->name = strdup(parameter_name.c_str());

                std::string unit_name;
                status = get_unit_for_variable(this->m_ncid, i_var, &unit_name);
                this->par_loc[i_par_loc]->parameter[i_param]->unit = strdup(unit_name.c_str());
            }
            else if (ndims == 2)
            {
                int accepted = 0;
                int i_par_dim = 0;
                status = nc_inq_var(this->m_ncid, i_var, var_name, NULL, &ndims, NULL, &natts);
                for (int i = 0; i < ndims; i++)
                {
                    status = nc_inq_dim(this->m_ncid, par_dim_ids[i], dim_name, &par_dim[i]);

                    if (!strcmp(this->m_time_var_name, dim_name))
                    {
                        accepted += 1;
                    }
                    else if (par_dim[i] == 1)
                    {
                        accepted += 1;
                        i_par_dim = i;
                    }
                }
                if (accepted == 2)
                {
                    ndims = 1; // second dimension is 1, so consider only the first dimension
                    for (int i = 0; i < m_nr_par_loc; i++)
                    {
                        char * crd = strdup(this->par_loc[i]->location_var_name);
                        if (strstr("model_wide", (const char *)crd))
                        {
                            i_par_loc = i;
                            i_param = this->par_loc[i_par_loc]->nr_parameters;
                            this->par_loc[i_par_loc]->nr_parameters += 1;
                            m_nr_parameters = this->par_loc[i_par_loc]->nr_parameters;
                            free(crd);
                            break;
                        }
                        free(crd);
                    }
                    if (i_par_loc == -1 || i_param == -1)
                    {
                        continue;
                    }
                    // add this variable to the parameter list
                    this->par_loc[i_par_loc]->ndim = ndims;
                    ensure_capacity_parameters(i_par_loc, ndims);

                    this->par_loc[i_par_loc]->parameter[i_param]->ndim = ndims;
                    this->par_loc[i_par_loc]->parameter[i_param]->dim_id[0] = par_dim_ids[i_par_dim];
                    this->par_loc[i_par_loc]->parameter[i_param]->dim_val[0] = (long)par_dim[i_par_dim];
                    this->par_loc[i_par_loc]->parameter[i_param]->dim_name[0] = strdup(dim_name);

                    // because the coordinates attribute was not found; try long_name else use var_name
                    std::string parameter_name;
                    status = get_name_for_variable(this->m_ncid, i_var, &parameter_name);
                    m_yaxis_label = QString(var_name);
                    this->par_loc[i_par_loc]->parameter[i_param]->name = strdup(parameter_name.c_str());

                    std::string unit_name;
                    status = get_unit_for_variable(this->m_ncid, i_var, &unit_name);
                    this->par_loc[i_par_loc]->parameter[i_param]->unit = strdup(unit_name.c_str());

                    std::string comment;
                    status = get_comment_for_variable(this->m_ncid, i_var, &comment);
                    this->par_loc[i_par_loc]->parameter[i_param]->comment = strdup(comment.c_str());
                }
            }
        }
    }
    free(dim_name); dim_name = NULL;
    free(var_name); var_name = NULL;
}
long TSFILE::get_count_parameters(long i_par_loc)
{
    if (this->par_loc[i_par_loc]->nr_parameters == 0)
    {
        QMessageBox::warning(NULL, QString(getprogramstring_plotcfts()) + " - Warning", QObject::tr("No parameters found in file: %1").arg(this->tsfilefilename));
    }
    return this->par_loc[i_par_loc]->nr_parameters;
}
struct _parameter * TSFILE::get_parameters(long i_par_loc)
{
    struct _parameter * param;
    m_nr_parameters = this->par_loc[i_par_loc]->nr_parameters;
    param = (struct _parameter *) malloc(sizeof(struct _parameter) * m_nr_parameters);
    for (long i = 0; i < m_nr_parameters; i++)
    {
        param[i].name = this->par_loc[i_par_loc]->parameter[i]->name != nullptr
            ? strdup(this->par_loc[i_par_loc]->parameter[i]->name) : strdup("");
        param[i].unit = this->par_loc[i_par_loc]->parameter[i]->unit != nullptr
            ? strdup(this->par_loc[i_par_loc]->parameter[i]->unit) : strdup("");
        param[i].comment = this->par_loc[i_par_loc]->parameter[i]->comment != nullptr
            ? strdup(this->par_loc[i_par_loc]->parameter[i]->comment)
            : strdup("");
        param[i].ndim = this->par_loc[i_par_loc]->parameter[i]->ndim;
        param[i].dim_id = (long *)malloc(sizeof(long) * param[i].ndim);
        param[i].dim_val = (long *)malloc(sizeof(long) * param[i].ndim);
        param[i].dim_name = (char **)malloc(sizeof(char *) * param[i].ndim);
        for (long j = 0; j < param[i].ndim; j++)
        {
            param[i].dim_id[j] = this->par_loc[i_par_loc]->parameter[i]->dim_id[j];
            param[i].dim_val[j] = this->par_loc[i_par_loc]->parameter[i]->dim_val[j];
            param[i].dim_name[j] = this->par_loc[i_par_loc]->parameter[i]->dim_name[j] != nullptr
                ? strdup(this->par_loc[i_par_loc]->parameter[i]->dim_name[j]) : strdup("");
        }
        param[i].pre_selected = this->par_loc[i_par_loc]->parameter[i]->pre_selected;
    }
    return param;
}

long TSFILE::put_parameter(long i_par_loc, long i, struct _parameter * param)
{
    if (param == nullptr || i_par_loc < 0 || i_par_loc >= m_nr_par_loc ||
        par_loc[i_par_loc] == nullptr || i < 0 ||
        i >= par_loc[i_par_loc]->nr_parameters ||
        par_loc[i_par_loc]->parameter[i] == nullptr ||
        par_loc[i_par_loc]->parameter[i]->ndim != param[i].ndim)
        return 1;

    _parameter* destination = par_loc[i_par_loc]->parameter[i];
    free(destination->name);
    free(destination->unit);
    free(destination->comment);
    if (destination->dim_name != nullptr)
    {
        for (long j = 0; j < destination->ndim; ++j)
            free(destination->dim_name[j]);
    }

    destination->name = param[i].name != nullptr ? strdup(param[i].name) : strdup("");
    destination->unit = param[i].unit != nullptr ? strdup(param[i].unit) : strdup("");
    destination->comment = param[i].comment != nullptr ? strdup(param[i].comment) : strdup("");
    destination->ndim = param[i].ndim;
    for (long j = 0; j < param[i].ndim; ++j)
    {
        destination->dim_id[j] = param[i].dim_id[j];
        destination->dim_val[j] = param[i].dim_val[j];
        destination->dim_name[j] = param[i].dim_name[j] != nullptr
            ? strdup(param[i].dim_name[j]) : strdup("");
    }
    destination->pre_selected = param[i].pre_selected;
    return 0;
}

long TSFILE::read_locations()
{
    // look for variable with cf_role == timeseries_id, that are the locations
    int ndims, nvars, natts, nunlimited;
    long status = 0;
    long location_name_varid;
    char * cf_role;
    char * dim_name;
    char * var_name;
    size_t length;
    size_t mem_length;
    long i_par_loc = -1;
    long * sn_dims; // station names dimensions
    bool model_wide_found = false;
    bool model_wide_exist = false;

    if (this->m_time_var_name == NULL)
    {
        status = 1;
        return status;
    }

    m_nr_par_loc = 0;

    dim_name = (char *)malloc(sizeof(char) * (NC_MAX_NAME + 1));
    var_name = (char *)malloc(sizeof(char) * (NC_MAX_NAME + 1));

    status = nc_inq(this->m_ncid, &ndims, &nvars, &natts, &nunlimited);
    // cf_role = timeseries_id
    for (long i_var = 0; i_var < nvars; i_var++)
    {
        length = (size_t) -1;
        status = nc_inq_attlen(this->m_ncid, i_var, "cf_role", &length);
        if (status == NC_NOERR)
        {
            cf_role = (char *)malloc(sizeof(char) * (length + 1));
            status = nc_get_att(this->m_ncid, i_var, "cf_role", cf_role);
            cf_role[length] = '\0';

            if (!strcmp(cf_role, "timeseries_id"))
            {
                nc_type nctype;
                location_name_varid = i_var;
                status = nc_inq_var(this->m_ncid, location_name_varid, var_name, &nctype, &ndims, NULL, &natts);
                for (int i = 0; i < m_nr_par_loc; i++)
                {
                    if (!strcmp(this->par_loc[i]->location_var_name, var_name))
                    {
                        model_wide_found = true;  // voeg geen nieuwe stations toe, want model_wide zit er al in.
                        i_par_loc = i;
                        break;
                    }
                    if (!strcmp(this->par_loc[i]->location_var_name, "model_wide"))
                    {
                        // current var_name is not model_wide, if there is a model_wide location swap it to the last par_loc index
                        model_wide_exist = true;
                        i_par_loc = i;
                    }
                }

                if (!model_wide_found)
                {
                    m_nr_par_loc += 1;
                    ensure_capacity_par_loc(m_nr_par_loc);
                    if (model_wide_exist)
                    {
                        struct _par_loc * tmp = this->par_loc[i_par_loc];
                        this->par_loc[i_par_loc] = this->par_loc[m_nr_par_loc - 1];
                        this->par_loc[m_nr_par_loc - 1] = tmp;
                    }
                    else
                    {
                        i_par_loc = m_nr_par_loc - 1;
                    }
                }
                this->par_loc[i_par_loc]->location_var_name = strdup(var_name);
                length = (size_t) -1;
                status = nc_inq_attlen(this->m_ncid, location_name_varid, "long_name", &length);
                if (status == NC_NOERR)
                {
                    char * long_name = (char *)malloc(sizeof(char) * (length + 1));
                    status = nc_get_att(this->m_ncid, location_name_varid, "long_name", long_name);
                    long_name[length] = '\0';
                    this->par_loc[i_par_loc]->location_long_name = strdup(long_name);
                    //free(long_name);
                }
                else
                {
                    this->par_loc[i_par_loc]->location_long_name = strdup(var_name);
                }

                sn_dims = (long *)malloc(sizeof(long *)*ndims);
                status = nc_inq_vardimid(this->m_ncid, location_name_varid, (int*)sn_dims);

                mem_length = 1;
                name_len = (size_t) -1;
                for (long j = 0; j < ndims; j++)
                {
                    length = (size_t) -1;
                    status = nc_inq_dim(this->m_ncid, sn_dims[j], dim_name, &length);

                    if (strstr(dim_name, "len") || name_len == -1 && j == 1)  // second dimension is the string length if not already set
                    {
                        name_len = length;
                    }
                    else
                    {
                        this->par_loc[i_par_loc]->location_dim_name = strdup(dim_name);
                        this->m_nr_locations = (long)length;
                    }
                    mem_length = mem_length * length;
                }
                ensure_capacity_locations(i_par_loc, m_nr_locations);
                // reading 64 strings for each location, length of string??
                if (nctype == NC_STRING && ndims == 1)
                {
                    int est_mem_length = m_nr_locations * 101;  // estimated average station name length = 101 (incl. sluit-nul)
                    char** tmp_char = (char**)malloc(sizeof(char*) * est_mem_length);
                    status = nc_get_var_string(this->m_ncid, location_name_varid, tmp_char);
                    for (int k = 0; k < m_nr_locations; ++k)
                    {
                        length += std::strlen(tmp_char[k]);
                        QString qname = QString::fromStdString(tmp_char[k]).toUtf8();
                        this->par_loc[i_par_loc]->location[k]->name = new QString(qname);
                    }
                    free(tmp_char);
                    if (length >= est_mem_length)
                    {
                        QString msg1("\nTotal number of ASCII charcaters exceeds");
                        QString msg2 = QString::number(est_mem_length);
                        QMessageBox::critical(0, QString(getprogramstring_plotcfts()) + " - " + "Reading location names", QString("%1: %2").arg(msg1).arg(msg2));
                        status = 1;
                        return status;
                    }
                }
                else if (nctype == NC_STRING && ndims == 2)
                {
                    char ** location_strings = (char **)malloc(sizeof(char *) * (mem_length)+1);
                    status = nc_get_var_string(this->m_ncid, location_name_varid, location_strings);
                    QString janm = QString("JanM");
                    for (int k = 0; k < m_nr_locations; k++)
                    {
                        janm = QString("");
                        for (int k2 = 0; k2 < name_len; k2++)
                        {
                            auto toUtf8 = QStringDecoder(QStringDecoder::Utf8);
                            QByteArray encodedString = *(location_strings + k * name_len + k2);
                            QString str = toUtf8(encodedString);
                            janm = janm + str;
                        }
                        this->par_loc[i_par_loc]->location[k]->name = new QString(janm);
                    }
                    free(location_strings);
                }
                else if (nctype == NC_CHAR)
                {
                    char * location_chars = (char *)malloc(sizeof(char *) * (mem_length)+1);
                    status = nc_get_var_text(this->m_ncid, location_name_varid, location_chars);
                    char * janm = (char *)malloc(sizeof(char)*(name_len + 1));
                    janm[name_len] = '\0';
                    for (int k = 0; k < m_nr_locations; k++)
                    {
                        (void)strncpy_s(janm, name_len + 1, location_chars + k * name_len, name_len);
                        this->par_loc[i_par_loc]->location[k]->name = new QString(janm);
                    }
                    free(janm);
                    janm = nullptr;
                    free(location_chars);
                    location_chars = nullptr;
                }
                else
                {
                    // trying to read unsupported variable
                }

                this->par_loc[i_par_loc]->nr_locations = this->m_nr_locations;
                free(sn_dims);
            }
            free(cf_role);
        }
        else
        {
            // no cf_role == timeseries_id found, so search for variables with only the timedimension and add the location with name "model wide"
            model_wide_found = false;
            location_name_varid = i_var;
            status = nc_inq_var(this->m_ncid, location_name_varid, var_name, NULL, &ndims, NULL, &natts);
            if (ndims == 1)
            {
                sn_dims = (long *)malloc(sizeof(long)*ndims);
                status = nc_inq_vardimid(this->m_ncid, location_name_varid, (int*)sn_dims);
                status = nc_inq_dim(this->m_ncid, sn_dims[0], dim_name, &length);
                if (!strcmp(this->m_time_var_name, dim_name))
                {
                    for (int i = 0; i < m_nr_par_loc; i++)
                    {
                        if (!strcmp(this->par_loc[i]->location_var_name, "model_wide"))
                        {
                            model_wide_found = true;
                        }
                    }
                    if (!model_wide_found)
                    {
                        m_nr_par_loc += 1;
                        i_par_loc = m_nr_par_loc - 1;
                        ensure_capacity_par_loc(m_nr_par_loc);
                        this->par_loc[i_par_loc]->location_var_name = strdup("model_wide");
                        this->par_loc[i_par_loc]->location_long_name = strdup("Model wide");
                        this->par_loc[i_par_loc]->location_dim_name = strdup("");
                        this->par_loc[i_par_loc]->nr_locations = 1;
                        ensure_capacity_locations(i_par_loc, 1);
                        this->par_loc[i_par_loc]->location[0]->name = new QString("Model wide");
                    }
                }
                free(sn_dims);
            }
            else if (ndims == 2)  //two dimensions, one is the time and the other has dimesion 1.
            {
                int accepted = 0;
                sn_dims = (long *)malloc(sizeof(long *)*ndims);
                status = nc_inq_vardimid(this->m_ncid, location_name_varid, (int*)sn_dims);
                for (int i = 0; i < ndims; i++)
                {
                    status = nc_inq_dim(this->m_ncid, sn_dims[i], dim_name, &length);

                    if (!strcmp(this->m_time_var_name, dim_name))
                    {
                        accepted += 1;
                    }
                    else if (length == 1 && ndims == 1)
                    {
                        accepted += 1;
                    }
                }
                if (accepted == 2)
                {
                    for (int i = 0; i < m_nr_par_loc; i++)
                    {
                        if (!strcmp(this->par_loc[i]->location_var_name, "model_wide"))
                        {
                            model_wide_found = true;
                        }
                    }
                    if (!model_wide_found)
                    {
                        m_nr_par_loc += 1;
                        i_par_loc = m_nr_par_loc - 1;
                        ensure_capacity_par_loc(m_nr_par_loc);
                        this->par_loc[i_par_loc]->location_var_name = strdup("model_wide");
                        this->par_loc[i_par_loc]->location_long_name = strdup("Model wide");
                        this->par_loc[i_par_loc]->nr_locations = 1;
                        this->par_loc[i_par_loc]->location[0]->name = new QString("Model wide");
                    }
                }
                free(sn_dims);
            }
        }
    }
    free(dim_name);
    free(var_name);
    return status;
}

long TSFILE::get_count_par_loc()
{
    return this->m_nr_par_loc;
}
char * TSFILE::get_par_loc_long_name(long i_par_loc)
{
    return this->par_loc[i_par_loc]->location_long_name;
}

long TSFILE::get_count_locations(long i_par_loc)
{
    return this->par_loc[i_par_loc]->nr_locations;
}

struct _location *  TSFILE::get_locations(long i_par_loc)
{
    struct _location * location;
    long nr_loc = this->par_loc[i_par_loc]->nr_locations;
    location = (struct _location *) malloc(sizeof(struct _location) * nr_loc);
    for (long i = 0; i < nr_loc; i++)
    {
        location[i].name = this->par_loc[i_par_loc]->location[i]->name;
        location[i].pre_selected = this->par_loc[i_par_loc]->location[i]->pre_selected;
    }

    return location;
}

long TSFILE::put_location(long i_par_loc, long i, struct _location * location)
{
    long status = 0;
    this->par_loc[i_par_loc]->location[i]->name = location[i].name;
    this->par_loc[i_par_loc]->location[i]->pre_selected = location[i].pre_selected;

    return status;
}

void TSFILE::read_global_attributes()
{
    if (global_attributes != nullptr)
    {
        // Release the previous metadata snapshot before rereading the file.
        for (int i = 0; i < global_attributes->count; ++i)
        {
            _global_attribute* attribute = global_attributes->attribute[i];
            if (attribute != nullptr)
            {
                free(attribute->name);
                free(attribute->cvalue);
                free(attribute->ivalue);
                free(attribute->rvalue);
                free(attribute->dvalue);
                free(attribute);
            }
        }
        free(global_attributes->attribute);
        free(global_attributes);
        global_attributes = nullptr;
    }

    long status;
    int ndims, nvars, natts, nunlimited;
    nc_type att_type;
    size_t att_length;

    char * att_name_c = (char *)malloc(sizeof(char) * (NC_MAX_NAME + 1));
    att_name_c[0] = '\0';

    status = nc_inq(this->m_ncid, &ndims, &nvars, &natts, &nunlimited);
    if (status != NC_NOERR)
    {
        free(att_name_c);
        return;
    }

    this->global_attributes = (_global_attributes *) calloc(1, sizeof(_global_attributes));
    this->global_attributes->count = natts;
    this->global_attributes->attribute = (_global_attribute **) calloc(static_cast<size_t>(natts), sizeof(_global_attribute *));
    for (long i = 0; i < natts; i++)
    {
        this->global_attributes->attribute[i] = (_global_attribute *)calloc(1, sizeof(_global_attribute));
    }

    for (long i = 0; i < natts; i++)
    {
        status = nc_inq_attname(this->m_ncid, NC_GLOBAL, i, att_name_c);
        status = nc_inq_att(this->m_ncid, NC_GLOBAL, att_name_c, &att_type, &att_length);
        this->global_attributes->attribute[i]->name = strdup(att_name_c);
        this->global_attributes->attribute[i]->type = static_cast<int>(att_type);
        this->global_attributes->attribute[i]->length = (int) att_length;
        this->global_attributes->attribute[i]->cvalue = NULL;
        //global_attributes->attribute[i]->svalue = NULL;
        this->global_attributes->attribute[i]->ivalue = NULL;
        this->global_attributes->attribute[i]->rvalue = NULL;
        this->global_attributes->attribute[i]->dvalue = NULL;
        if (att_type == NC_CHAR)
        {
            char * att_value_c = (char *)malloc(sizeof(char) * (att_length + 1));
            att_value_c[0] = '\0';
            status = nc_get_att_text(this->m_ncid, NC_GLOBAL, att_name_c, att_value_c);
            att_value_c[att_length] = '\0';
            this->global_attributes->attribute[i]->cvalue = strdup(att_value_c);
            free(att_value_c);
            att_value_c = nullptr;
        }
    }
    free(att_name_c);
}
struct _global_attributes * TSFILE::get_global_attributes()
{
    return this->global_attributes;
}

std::vector<double> TSFILE::get_time_series(long cb_index, std::string param_name, long loc_id, long layer_id)
{
    int ndims, nvars, natts, nunlimited;
    nc_type nc_type;
    long status;
    long par_id = -1;
    long nr_loc;
    int nr_layers;
    size_t length;
    std::vector<double> y_array;
    size_t mem_length;
    char * dim_name;
    char * var_name;

    std::vector<int> var_dims; // NetCDF dimension IDs (the API requires int)
    dim_name = (char *)malloc(sizeof(char) * (NC_MAX_NAME + 1));
    var_name = (char *)malloc(sizeof(char) * (NC_MAX_NAME + 1));

    status = nc_open(this->tsfilefilename, NC_NOWRITE, &this->m_ncid);
    if (status != NC_NOERR)
    {
        free(dim_name);
        free(var_name);
        return {};
    }
    status = nc_inq(this->m_ncid, &ndims, &nvars, &natts, &nunlimited);
    if (status != NC_NOERR)
    {
        nc_close(this->m_ncid);
        this->m_ncid = -1;
        free(dim_name);
        free(var_name);
        return {};
    }
    for (long i = 0; i < nvars; i++)
    {
        // look for the var_id of the nc_variable with long_name "parameter"
        length = (size_t) -1;
        status = nc_inq_attlen(this->m_ncid, i, "long_name", &length);
        if (status == NC_NOERR)
        {
            std::string tmp_name;
            get_name_for_variable(this->m_ncid, i, &tmp_name);
            if (param_name == tmp_name)
            {
                par_id = i;
                break;
            }
        }
        else
        {
            // try var_name
            status = nc_inq_var(this->m_ncid, i, var_name, NULL, NULL, NULL, NULL);
            std::string tmp_name(var_name);
            if (param_name == tmp_name)
            {
                par_id = i;
                break;
            }
        }
    }

    // retrieve the data belonging to the parameter variable
    if (par_id < 0)
    {
        nc_close(this->m_ncid);
        this->m_ncid = -1;
        free(dim_name);
        free(var_name);
        return {};
    }

    status = nc_inq_var(this->m_ncid, static_cast<int>(par_id), var_name, &nc_type, &ndims, NULL, &natts);
    if (status != NC_NOERR || ndims <= 0)
    {
        nc_close(this->m_ncid);
        this->m_ncid = -1;
        free(dim_name);
        free(var_name);
        return {};
    }

    var_dims.resize(static_cast<size_t>(ndims));
    status = nc_inq_vardimid(this->m_ncid, static_cast<int>(par_id), var_dims.data());
    if (status != NC_NOERR)
    {
        nc_close(this->m_ncid);
        this->m_ncid = -1;
        free(dim_name);
        free(var_name);
        return {};
    }

    nr_loc = this->get_count_locations(cb_index);
    nr_layers = 1;
    
    mem_length = 1;
    for (int i = 0; i < ndims; i++)
    {
        status = nc_inq_dim(this->m_ncid, var_dims[i], dim_name, &length);
        if (status != NC_NOERR)
        {
            nc_close(this->m_ncid);
            this->m_ncid = -1;
            free(dim_name);
            free(var_name);
            return {};
        }
        if (i == 2) nr_layers = static_cast<int>(length);  // third dimension is the layer
        mem_length *= length;
    }
    if (nr_loc <= 0 || loc_id < 0 || loc_id >= nr_loc ||
        (layer_id >= 0 && layer_id >= nr_layers))
    {
        nc_close(this->m_ncid);
        this->m_ncid = -1;
        free(dim_name);
        free(var_name);
        return {};
    }

    START_TIMERN(get_time_series1);
    if (nc_type == NC_DOUBLE)
    {
        double fillValue = NC_FILL_DOUBLE;
        if (nc_inq_att(this->m_ncid, static_cast<int>(par_id), "_FillValue", nullptr, nullptr) == NC_NOERR)
            status = nc_get_att_double(this->m_ncid, static_cast<int>(par_id), "_FillValue", &fillValue);

        y_array.resize(mem_length);
        status = nc_get_var_double(this->m_ncid, static_cast<int>(par_id), y_array.data());
        if (status != NC_NOERR)
        {
            nc_close(this->m_ncid);
            this->m_ncid = -1;
            free(dim_name);
            free(var_name);
            return {};
        }
        for (double& value : y_array)
            if (value == fillValue) value = std::numeric_limits<double>::quiet_NaN();
    }
    else if (nc_type == NC_FLOAT)
    {
        float fillValue = NC_FILL_FLOAT;
        if (nc_inq_att(this->m_ncid, static_cast<int>(par_id), "_FillValue", nullptr, nullptr) == NC_NOERR)
            status = nc_get_att_float(this->m_ncid, static_cast<int>(par_id), "_FillValue", &fillValue);

        std::vector<float> values(mem_length);
        status = nc_get_var_float(this->m_ncid, static_cast<int>(par_id), values.data());
        if (status != NC_NOERR)
        {
            nc_close(this->m_ncid);
            this->m_ncid = -1;
            free(dim_name);
            free(var_name);
            return {};
        }
        y_array.resize(mem_length);
        for (size_t i = 0; i < mem_length; ++i)
            y_array[i] = (values[i] == fillValue)
                ? std::numeric_limits<double>::quiet_NaN()
                : static_cast<double>(values[i]);
    }
    else if (nc_type == NC_INT)
    {
        int fillValue = NC_FILL_INT;
        if (nc_inq_att(this->m_ncid, static_cast<int>(par_id), "_FillValue", nullptr, nullptr) == NC_NOERR)
            status = nc_get_att_int(this->m_ncid, static_cast<int>(par_id), "_FillValue", &fillValue);

        std::vector<int> values(mem_length);
        status = nc_get_var_int(this->m_ncid, static_cast<int>(par_id), values.data());
        if (status != NC_NOERR)
        {
            nc_close(this->m_ncid);
            this->m_ncid = -1;
            free(dim_name);
            free(var_name);
            return {};
        }
        y_array.resize(mem_length);
        for (size_t i = 0; i < mem_length; ++i)
            y_array[i] = (values[i] == fillValue)
                ? std::numeric_limits<double>::quiet_NaN()
                : static_cast<double>(values[i]);
    }
    else if (nc_type == NC_INT64)
    {
        long long fillValue = NC_FILL_INT64;
        if (nc_inq_att(this->m_ncid, static_cast<int>(par_id), "_FillValue", nullptr, nullptr) == NC_NOERR)
            status = nc_get_att_longlong(this->m_ncid, static_cast<int>(par_id), "_FillValue", &fillValue);

        std::vector<long long> values(mem_length);
        status = nc_get_var_longlong(this->m_ncid, static_cast<int>(par_id), values.data());
        if (status != NC_NOERR)
        {
            nc_close(this->m_ncid);
            this->m_ncid = -1;
            free(dim_name);
            free(var_name);
            return {};
        }
        y_array.resize(mem_length);
        for (size_t i = 0; i < mem_length; ++i)
            y_array[i] = (values[i] == fillValue)
                ? std::numeric_limits<double>::quiet_NaN()
                : static_cast<double>(values[i]);
    }
    else
    {
        QMessageBox::warning(NULL, QString(getprogramstring_plotcfts()) + " - Warning", QString("NetCDF data type not supported (nc_type = \"%1\").").arg(nc_type));
        nc_close(this->m_ncid);
        this->m_ncid = -1;
        free(dim_name);
        free(var_name);
        return {};
    }
    STOP_TIMER(get_time_series1);
    //select colum loc_id from variable "parameter"
    START_TIMER(get_time_series2);
    long ii_layer = std::max(0L, layer_id);
    m_y_values.clear();
    m_y_values.resize(this->datetime_ntimes);
    for (size_t i_times = 0; i_times < this->datetime_ntimes; ++i_times)
    {
        const size_t index = static_cast<size_t>(ii_layer + nr_layers * loc_id)
                           + static_cast<size_t>(nr_layers * nr_loc) * i_times;
        if (index >= y_array.size())
        {
            m_y_values.clear();
            nc_close(this->m_ncid);
            this->m_ncid = -1;
            free(dim_name);
            free(var_name);
            return {};
        }
        m_y_values[i_times] = y_array[index];
    }
    STOP_TIMER(get_time_series2);
    free(dim_name); dim_name = nullptr;
    free(var_name); var_name = nullptr;

    status = nc_close(this->m_ncid);
    this->m_ncid = -1;
    if (status != NC_NOERR) {
        // The data have already been read; report close failures through diagnostics if needed.
    }
    return m_y_values;
}

bool TSFILE::get_pre_selection()
{
    return this->m_pre_selection;
}
void TSFILE::put_pre_selection(bool selection)
{
    this->m_pre_selection = selection;
}

int TSFILE::get_cb_parloc_index()
{
    return this->m_cb_parloc_index;
}
void TSFILE::put_cb_parloc_index(int selection)
{
    this->m_cb_parloc_index = selection;
}

void TSFILE::ensure_capacity_par_loc(long nr_par_loc)
{
    long i_par_loc = nr_par_loc-1;
    if (nr_par_loc == 1)
    {
        // make room for the first set of parameters and locations
        this->par_loc = (struct _par_loc **)malloc(sizeof(struct _par_loc *) * (i_par_loc + 1));
    }
    else
    {
        this->par_loc = (struct _par_loc **)realloc(this->par_loc, sizeof(struct _par_loc *) * (i_par_loc + 1));
    }
    this->par_loc[i_par_loc] = (struct _par_loc *) malloc(sizeof(struct _par_loc) * 1);
    this->par_loc[i_par_loc]->location_var_name = NULL;
    this->par_loc[i_par_loc]->location_long_name = NULL;
    this->par_loc[i_par_loc]->location_dim_name = NULL;
    this->par_loc[i_par_loc]->parameter = NULL;
    this->par_loc[i_par_loc]->location = NULL;
    this->par_loc[i_par_loc]->ndim = 0;
    this->par_loc[i_par_loc]->nr_parameters = 0;
    this->par_loc[i_par_loc]->nr_locations = 0;
    this->par_loc[i_par_loc]->pre_selection = false;
}
void TSFILE::ensure_capacity_parameters(long i_par_loc, long ndims)
{
    long i_param;
    if (m_nr_parameters == 1)
    {
        this->par_loc[i_par_loc]->parameter = (struct _parameter **) malloc(sizeof(struct _parameter *) * m_nr_parameters);
    }
    else if (m_nr_parameters > 1)
    {
        this->par_loc[i_par_loc]->parameter = (struct _parameter **) realloc(this->par_loc[i_par_loc]->parameter, sizeof(struct _parameter *) * m_nr_parameters);
    }
    i_param = this->par_loc[i_par_loc]->nr_parameters - 1;
    this->par_loc[i_par_loc]->parameter[i_param] = (struct _parameter *) calloc(1, sizeof(struct _parameter));
    this->par_loc[i_par_loc]->parameter[i_param]->pre_selected = 0;
    this->par_loc[i_par_loc]->parameter[i_param]->dim_id = (long *)malloc(sizeof(long) * ndims);
    this->par_loc[i_par_loc]->parameter[i_param]->dim_val = (long *)malloc(sizeof(long) * ndims);
    this->par_loc[i_par_loc]->parameter[i_param]->dim_name = (char **)calloc(static_cast<size_t>(ndims), sizeof(char *));
    //this->par_loc[i_par_loc]->parameter[i_param]->pre_selected = 0;
}
void TSFILE::ensure_capacity_locations(long i_par_loc, long nr_locations)
{
    this->par_loc[i_par_loc]->location = (struct _location **) malloc(sizeof(struct _location *) * nr_locations);
    for (int i = 0; i < nr_locations; i++)
    {
        this->par_loc[i_par_loc]->location[i] = (struct _location *) calloc(1, sizeof(struct _location));
        this->par_loc[i_par_loc]->location[i]->name = new QString("");
        this->par_loc[i_par_loc]->location[i]->pre_selected = 0;
    }
}
//------------------------------------------------------------------------------
int TSFILE::get_attribute(int ncid, int i_var, std::string att_name, std::string* att_value)
{
    size_t length = 0;
    int status = -1;

    status = nc_inq_attlen(ncid, i_var, att_name.c_str(), &length);
    if (status != NC_NOERR)
    {
        *att_value = "";
    }
    else
    {
        att_value->resize(length);
        status = nc_get_att(ncid, i_var, att_name.c_str(), att_value->data());
    }
    return status;
}
//------------------------------------------------------------------------------
int TSFILE::get_attribute(int ncid, int i_var, std::string att_name, double* att_value)
{
    int status = -1;

    status = nc_get_att_double(ncid, i_var, att_name.c_str(), att_value);

    return status;
}
//------------------------------------------------------------------------------
int TSFILE::get_attribute(int ncid, int i_var, std::string att_name, int* att_value)
{
    int status = -1;

    status = nc_get_att_int(ncid, i_var, att_name.c_str(), att_value);

    return status;
}
//------------------------------------------------------------------------------
int TSFILE::get_attribute(int ncid, int i_var, std::string att_name, long* att_value)
{
    int status = -1;

    status = nc_get_att_long(ncid, i_var, att_name.c_str(), att_value);

    return status;
}
//------------------------------------------------------------------------------
int TSFILE::get_name_for_variable(int ncid, int i_var, std::string* name)
{
    int status = 1;
    size_t length = (size_t)-1;
    status = nc_inq_attlen(ncid, i_var, "long_name", &length);
    if (status == NC_NOERR && length > 0)
    {
        name->reserve(length);
        status = get_attribute(ncid, i_var, std::string("long_name"), name);
    }
    else
    {
        status = nc_inq_attlen(ncid, i_var, "standard_name", &length);
        if (status == NC_NOERR && length > 0)
        {
            name->reserve(length);
            status = get_attribute(ncid, i_var, std::string("standard_name"), name);
        }
        else
        {
            std::vector<char> variableName(NC_MAX_NAME + 1, '\0');
            status = nc_inq_varname(ncid, i_var, variableName.data());
            if (status == NC_NOERR)
                *name = this->trim(std::string(variableName.data()));
        }
    }
    return status;
}
//------------------------------------------------------------------------------
int TSFILE::get_unit_for_variable(int ncid, int i_var, std::string* name)
{
    int status = 1;
    size_t length = (size_t)-1;
    status = nc_inq_attlen(ncid, i_var, "units", &length);
    if (status == NC_NOERR && length > 0)
    {
        name->reserve(length);
        status = get_attribute(this->m_ncid, i_var, std::string("units"), name);
    }
    else
    {
        name->reserve(2);  // extra '\0'
        *name = "?";
        status = 0;
    }
    return status;
}
//------------------------------------------------------------------------------
int TSFILE::get_comment_for_variable(int ncid, int i_var, std::string* name)
{
    int status = 1;
    size_t length = (size_t)-1;
    status = nc_inq_attlen(ncid, i_var, "comment", &length);
    if (status == NC_NOERR && length > 0)
    {
        name->resize(length);
        status = get_attribute(this->m_ncid, i_var, std::string("comment"), name);
    }
    else
    {
        *name = "";
        status = 0;
    }
    return status;
}
//------------------------------------------------------------------------------
int TSFILE::get_comment(int ncid, int i_var, std::string att_name, std::string * att_value)
{
    size_t length = 0;
    int status = -1;

    status = nc_inq_attlen(ncid, i_var, att_name.c_str(), &length);
    if (status != NC_NOERR)
    {
        *att_value = "";
    }
    else
    {
        att_value->resize(length);
        status = nc_get_att(ncid, i_var, att_name.c_str(), att_value->data());
    }
    return status;
}
//------------------------------------------------------------------------------


std::string TSFILE::trim(std::string str)
{
    boost::algorithm::trim(str);
    return str;
}
char* TSFILE::trim(char* string)
{
    if (string == nullptr)
        return nullptr;

    char* first = string;
    while (*first == ' ' || *first == '\t' || *first == '\n' || *first == '\r')
        ++first;

    char* last = first + std::strlen(first);
    while (last > first &&
           (last[-1] == ' ' || last[-1] == '\t' ||
            last[-1] == '\n' || last[-1] == '\r'))
        --last;

    const std::size_t length = static_cast<std::size_t>(last - first);
    std::memmove(string, first, length);
    string[length] = '\0';
    return string;
}
