// ProcessRunner.cpp : Defines the entry point for the console application.
//

// UH10 and UH50 are usb paths

#include "stdafx.h"

#define MAX_LINES 20
#define MAX_LINE_LENGTH 256

const _TCHAR* GetConfigElement(_TCHAR* line, int num)
{
    const _TCHAR* tok;
    for (tok = _tcstok(line, _T(","));
        tok && *tok;
        tok = _tcstok(NULL, _T(",\n")))
    {
        if (!--num)
            return tok;
    }
    return NULL;
}


int ReadConfigFileLineByLine(_TCHAR* filePath, _TCHAR (*lines)[MAX_LINE_LENGTH]) {
	// _TCHAR lines[MAX_LINES][MAX_LINE_LENGTH];
	int lineCount = 0;

	FILE *file = _tfopen(filePath, _T("r"));

	if (file == NULL) {
        return 0;
    }

	while (lineCount < MAX_LINES && _fgetts(lines[lineCount], MAX_LINE_LENGTH, file) != NULL) {
        // Remove newline character if present
        if (lines[lineCount][_tcslen(lines[lineCount]) - 1] == _T('\n')) {
            lines[lineCount][_tcslen(lines[lineCount]) - 1] = _T('\0');
        }
        lineCount++;
    }

    fclose(file);

	return lineCount;
}


void StartProcess(_TCHAR* process, _TCHAR* args) {
	PROCESS_INFORMATION pi;
	STARTUPINFO si = { sizeof(si) };

	if ( CreateProcess(process, args, NULL, NULL, FALSE, 0, NULL, NULL, &si, &pi) == 0 ) {
		_tprintf(_T("Could not start process: %d\n"), GetLastError());
	} else {
		CloseHandle(pi.hProcess);
    	CloseHandle(pi.hThread);
	}
}


int _tmain(int argc, _TCHAR* argv[])
{
	const _TCHAR* fallbackPath = _T("\\UH10\\run.txt");
	_TCHAR configPath[MAX_PATH];

	// Build candidate path: same directory as the running executable + "run.txt"
	_TCHAR exePath[MAX_PATH] = _T("");
	GetModuleFileName(NULL, exePath, MAX_PATH);
	_TCHAR* lastSlash = _tcsrchr(exePath, _T('\\'));
	if (lastSlash != NULL) {
		*(lastSlash + 1) = _T('\0');              // keep trailing backslash
		_tcscpy(configPath, exePath);
		_tcscat(configPath, _T("run.txt"));
	} else {
		_tcscpy(configPath, _T("run.txt"));
	}

	// Try the candidate path; fall back to \UH10\run.txt if not found
	FILE* probe = _tfopen(configPath, _T("r"));
	if (probe != NULL) {
		fclose(probe);
		_tprintf(_T("Config: %s\n"), configPath);
	} else {
		_tcscpy(configPath, fallbackPath);
		_tprintf(_T("Config: %s (fallback)\n"), configPath);
	}

	_TCHAR commandsToRun[MAX_LINES][MAX_LINE_LENGTH];

	int commandCount = ReadConfigFileLineByLine(configPath, commandsToRun);
	    // Print the stored lines
    for (int i = 0; i < commandCount; ++i) {
		_TCHAR* tmp = _tcsdup(commandsToRun[i]);;
		_TCHAR* args = _tcsdup(GetConfigElement(tmp, 2));
		_TCHAR* process = _tcsdup(GetConfigElement(tmp, 1));
        _tprintf(_T("Line %d: Executable: %s \t Arguments: %s\n"), i + 1, process, args);
		StartProcess(process, args);
    }
	return 0;
}

