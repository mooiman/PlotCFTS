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
#include <string>
#include "plotcfts_version.h"

#if defined(WIN64)
#   define strdup _strdup
#endif

#if defined(LINUX64)
static char plotcfts_build_string[] = { plotcfts_git_build };
static char plotcfts_version[] = {plotcfts_major "." plotcfts_minor "." plotcfts_revision "." plotcfts_git_build" (Linux64)"};
static char plotcfts_version_id[] = {"@(#)Mooiman, "plotcfts_program" Version "plotcfts_major "." plotcfts_minor "." plotcfts_revision "." plotcfts_git_build" (Linux64), "__DATE__", "__TIME__""};
#elif defined(UCRT64)
static char plotcfts_build_string[] = { plotcfts_git_build };
static char plotcfts_version[] = { plotcfts_major "." plotcfts_minor "." plotcfts_revision "." plotcfts_git_build " (UCRT64)" };
static char plotcfts_version_id[] = {"@(#)Mooiman, " plotcfts_program " Version " plotcfts_major "." plotcfts_minor "." plotcfts_revision "." plotcfts_git_build " (UCRT64), " __DATE__ ", " __TIME__ "" };
#elif defined(WIN32) || defined(WIN64)
static char plotcfts_build_string[] = { plotcfts_git_build };
static char plotcfts_version[] = { plotcfts_major "." plotcfts_minor "." plotcfts_revision "." plotcfts_git_build " (Win64)" };
static char plotcfts_version_id[] = {"@(#)Mooiman, " plotcfts_program " Version " plotcfts_major "." plotcfts_minor "." plotcfts_revision "." plotcfts_git_build " (Win64), " __DATE__ ", " __TIME__ "" };
#else
static char plotcfts_build_string[] = { plotcfts_git_build };
static char plotcfts_version[] = {plotcfts_major "." plotcfts_minor "." plotcfts_revision "." plotcfts_git_build" (Unknown)"};
static char plotcfts_version_id[] = {"@(#)Mooiman, "plotcfts_program" Version "plotcfts_major "." plotcfts_minor "." plotcfts_revision "." plotcfts_git_build" (Unknown), "__DATE__", "__TIME__""};
#endif
static char plotcfts_company_name[] = {"Mooiman"};
static char plotcfts_program_name[] = { plotcfts_program };

char * getfullversionstring_plotcfts(void)
{
    return strdup(plotcfts_version_id);
};
char * getversionstring_plotcfts(void)
{
    return strdup(plotcfts_version);
};
char * getcompanystring_plotcfts(void)
{
    return strdup(plotcfts_company_name);
};
char * getprogramstring_plotcfts(void)
{
    return strdup(plotcfts_program_name);
};
char * getgitbranchstring_plotcfts(void)
{
    return strdup(plotcfts_git_branch);
};
char * getgiturlstring_plotcfts(void)
{
    return strdup(plotcfts_git_source_url);
};
char * getgitbuildstring_plotcfts(void)
{
    return strdup(plotcfts_git_build);
};
char * getgitdatestring_plotcfts(void)
{
    return strdup(plotcfts_git_date);
};
