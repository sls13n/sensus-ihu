// CopyFile.cpp : Defines the entry point for the console application.
//

#include "stdafx.h"



int _tmain(int argc, _TCHAR* argv[])
{
	if (!CopyFile(argv[1], argv[2], FALSE)) 
		{
			_tprintf(_T("Could not copy file: %s \t to %s. Error: %d\n"), argv[1], argv[2], GetLastError()); 
			// return;
		}
	return 0;
}

