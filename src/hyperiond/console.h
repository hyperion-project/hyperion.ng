#include <Windows.h>
#include <fcntl.h>
#include <io.h>
#include <cstdio>

// Binds a CRT stream to an already redirected (file/pipe) standard handle
static bool bindRedirectedHandle(DWORD stdHandle, int fd)
{
	HANDLE const h = GetStdHandle(stdHandle);
	if (h == nullptr || h == INVALID_HANDLE_VALUE)
	{
		return false;
	}

	DWORD const type = GetFileType(h);
	if (type != FILE_TYPE_DISK && type != FILE_TYPE_PIPE)
	{
		return false;
	}

	int const newFd = _open_osfhandle(reinterpret_cast<intptr_t>(h), _O_TEXT);
	if (newFd == -1 || _dup2(newFd, fd) != 0)
	{
		return false;
	}
	setvbuf(fd == 1 ? stdout : stderr, nullptr, _IONBF, 0);
	return true;
}

bool openConsole(bool isShowConsole)
{
	// Keep output redirected to a file or pipe, e.g. "hyperiond > log.txt"
	bool const outRedirected = bindRedirectedHandle(STD_OUTPUT_HANDLE, 1);
	bool const errRedirected = bindRedirectedHandle(STD_ERROR_HANDLE, 2);
	if (outRedirected || errRedirected)
	{
		return true;
	}

	if (AttachConsole(ATTACH_PARENT_PROCESS))
	{
		FILE* fp;
		freopen_s(&fp, "CONOUT$", "w", stdout);
		freopen_s(&fp, "CONOUT$", "w", stderr);
		SetConsoleTitle(TEXT("Hyperion"));
		SetConsoleOutputCP(CP_UTF8);
		return true;
	}
	return false;
}
