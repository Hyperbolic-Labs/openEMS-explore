/*
*	Copyright (C) 2010 Thorsten Liebig (Thorsten.Liebig@gmx.de)
*
*	This program is free software: you can redistribute it and/or modify
*	it under the terms of the GNU General Public License as published by
*	the Free Software Foundation, either version 3 of the License, or
*	(at your option) any later version.
*
*	This program is distributed in the hope that it will be useful,
*	but WITHOUT ANY WARRANTY; without even the implied warranty of
*	MERCHANTABILITY or FITNESS FOR A PARTICULAR PURPOSE.  See the
*	GNU General Public License for more details.
*
*	You should have received a copy of the GNU General Public License
*	along with this program.  If not, see <http://www.gnu.org/licenses/>.
*/

#include <iostream>
#include <fstream>
#include <sstream>

#include "openems.h"

#include "tools/global.h"

#ifndef GIT_VERSION
#define GIT_VERSION "unknown:compiled@" __DATE__
#endif

#ifdef _WIN32
#define NOMINMAX
#include <windows.h>
#include <cstring>
#include <vector>
#endif

using namespace std;

#ifdef _WIN32
//! Keep the threads on the cores that share the largest L3 cache.
/*!
	On a CPU whose L3 caches differ in size, as a Ryzen 9 7950X3D with 96 and 32 MB,
	threads spread over both wait for the slower half and for each other's cache lines.
	Nothing is done if the caches are alike, if the process is restricted to some cores
	already, or if a number of threads is asked for that the cores do not have.
*/
static void PreferLargestCache(int argc, const char* argv[])
{
	DWORD_PTR mine = 0, all = 0;
	if (!GetProcessAffinityMask(GetCurrentProcess(), &mine, &all) || (mine != all))
		return;
	DWORD len = 0;
	GetLogicalProcessorInformationEx(RelationCache, NULL, &len);
	std::vector<char> buf(len);
	if (!len || !GetLogicalProcessorInformationEx(RelationCache, (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)buf.data(), &len))
		return;
	DWORD largest = 0, smallest = MAXDWORD;
	KAFFINITY mask = 0;
	for (DWORD off=0; off<len;)
	{
		const PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX info = (PSYSTEM_LOGICAL_PROCESSOR_INFORMATION_EX)(buf.data()+off);
		off += info->Size;
		if (info->Cache.Level != 3)
			continue;
		smallest = min(smallest, info->Cache.CacheSize);
		if (info->Cache.CacheSize > largest)
		{
			largest = info->Cache.CacheSize;
			mask = info->Cache.GroupMask.Mask;
		}
	}
	mask &= all;
	if ((largest <= smallest) || !mask)
		return;
	int threads = 0;
	for (int n=1; n<argc; ++n)
		if (strncmp(argv[n], "--numThreads=", 13) == 0)
			threads = atoi(argv[n]+13);
	if (threads > __builtin_popcountll(mask))
		return;
	SetProcessAffinityMask(GetCurrentProcess(), mask);
}
#endif

int main(int argc, const char* argv[])
{
#ifdef _WIN32
	PreferLargestCache(argc, argv);
#endif
	openEMS FDTD;

	openEMS::WelcomeScreen();

	if (argc<=1)
	{
		FDTD.showUsage();
		return -1;
	}

	try
	{
		// an unknown option or value throws
		g_settings.parseCommandLineArguments(argc, argv);

		int EC = FDTD.ParseFDTDSetup(argv[1]);
		if (!EC) {
			cerr << "openEMS - ParseFDTDSetup failed." << endl;
			return 1;
		}
		EC = FDTD.SetupFDTD();
		if (EC) return EC;
		FDTD.RunFDTD();
	}
	catch (const std::exception& e)
	{
		cerr << "openEMS: Error: " << e.what() << endl;
		return 1;
	}

	return 0;
}
