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
#ifndef __READ_JSON_H
#define __READ_JSON_H

#include <boost/property_tree/ptree.hpp>
#include <boost/lexical_cast.hpp>
#include <boost/property_tree/json_parser.hpp>

using namespace boost;
using namespace property_tree;

class READ_JSON
{
public:
    READ_JSON(std::string);
    ~READ_JSON();
    long get(std::string, std::vector<std::string> &);
    long get(std::string, std::vector<double> &);
    long find(std::string);
        
    void prop_get_json(boost::property_tree::ptree &, const std::string, std::vector<std::string> &);
    void prop_get_json(boost::property_tree::ptree &, const std::string, std::vector<double> &);
    template<class T> void gett(std::string, std::vector<T>);

private:
    std::string m_filename;
    boost::property_tree::ptree m_ptrtree;
};
#endif  // __READ_JSON_H
