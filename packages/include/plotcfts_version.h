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
#ifndef plotcfts_VERSION
#define plotcfts_VERSION

#define plotcfts_major "4"
#define plotcfts_minor "06"
#define plotcfts_revision "00"
#define plotcfts_build "1b27396"

#define plotcfts_company "Mooiman"
#define plotcfts_company_url "---"
#define plotcfts_source_url "https://github.com/Mooiman/plotcfts"
#define plotcfts_program "PlotCFTS"

/*=================================================== DO NOT MAKE CHANGES BELOW THIS LINE ===================================================================== */

extern "C" {
    extern char * getcompanystring_plotcfts(void);
    extern char * getfullversionstring_plotcfts(void);
    extern char * getprogramstring_plotcfts(void);
    extern char * getversionstring_plotcfts(void);
    extern char * getsourceurlstring_plotcfts(void);
}

#endif 
