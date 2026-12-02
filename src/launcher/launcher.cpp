//
// GRIFFON : lanceur stable.
//
// Rangé dans le dossier qui contient les versions de Griffon :
//   I:\GRIFFON\lanceur-griffon.exe
//   I:\GRIFFON\griffon-app-6\griffon.exe
//   I:\GRIFFON\griffon-app-7\griffon.exe   <- démarrée, car numéro le plus élevé
//
// Utilisation :
//   lanceur-griffon.exe [--attendre <pid>] [fichier à ouvrir]
//
// --attendre <pid> : attendre que ce processus (l'ancien Griffon, qui vient d'enregistrer) soit
// fermé avant de démarrer la nouvelle version. Les autres arguments sont transmis à griffon.exe.
//
// Un dossier n'est retenu que s'il contient griffon.exe, corelib.dll et plugins\, et pas
// « deploiement-en-cours.txt » (posé par deployer_griffon.bat pendant la copie).
//

#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <shellapi.h>

#include <cwctype>
#include <string>
#include <vector>

namespace {

const wchar_t* kTitle = L"Griffon";

bool fileExists(const std::wstring& _path)
{
    const DWORD attributes = GetFileAttributesW(_path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && !(attributes & FILE_ATTRIBUTE_DIRECTORY);
}

bool dirExists(const std::wstring& _path)
{
    const DWORD attributes = GetFileAttributesW(_path.c_str());
    return attributes != INVALID_FILE_ATTRIBUTES && (attributes & FILE_ATTRIBUTE_DIRECTORY);
}

std::wstring lower(std::wstring _text)
{
    for (auto& ch : _text) {
        ch = static_cast<wchar_t>(std::towlower(ch));
    }
    return _text;
}

/**
 * @brief « griffon-app » = 1, « griffon-app-7 » = 7, autre nom = -1
 */
int deploymentNumber(const std::wstring& _dirName)
{
    const std::wstring name = lower(_dirName);
    const std::wstring prefix = L"griffon-app";
    if (name.compare(0, prefix.size(), prefix) != 0) {
        return -1;
    }
    if (name.size() == prefix.size()) {
        return 1;
    }
    if (name[prefix.size()] != L'-' || name.size() == prefix.size() + 1
        || name.size() > prefix.size() + 7) {
        return -1;
    }
    int number = 0;
    for (size_t i = prefix.size() + 1; i < name.size(); ++i) {
        if (name[i] < L'0' || name[i] > L'9') {
            return -1;
        }
        number = number * 10 + (name[i] - L'0');
    }
    return number;
}

bool isCompleteDeployment(const std::wstring& _dir)
{
    return fileExists(_dir + L"\\griffon.exe") && fileExists(_dir + L"\\corelib.dll")
        && dirExists(_dir + L"\\plugins") && !fileExists(_dir + L"\\deploiement-en-cours.txt");
}

std::wstring launcherDir()
{
    std::vector<wchar_t> buffer(MAX_PATH);
    for (;;) {
        const DWORD length
            = GetModuleFileNameW(nullptr, buffer.data(), static_cast<DWORD>(buffer.size()));
        if (length == 0) {
            return {};
        }
        if (length < buffer.size()) {
            std::wstring path(buffer.data(), length);
            const auto slash = path.find_last_of(L"\\/");
            return slash == std::wstring::npos ? std::wstring() : path.substr(0, slash);
        }
        buffer.resize(buffer.size() * 2);
    }
}

std::wstring newestDeployment(const std::wstring& _root)
{
    WIN32_FIND_DATAW data;
    const HANDLE find = FindFirstFileW((_root + L"\\griffon-app*").c_str(), &data);
    if (find == INVALID_HANDLE_VALUE) {
        return {};
    }
    int bestNumber = -1;
    std::wstring best;
    do {
        if (!(data.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY)) {
            continue;
        }
        const int number = deploymentNumber(data.cFileName);
        if (number <= bestNumber) {
            continue;
        }
        const std::wstring dir = _root + L"\\" + data.cFileName;
        if (!isCompleteDeployment(dir)) {
            continue;
        }
        bestNumber = number;
        best = dir;
    } while (FindNextFileW(find, &data));
    FindClose(find);
    return best;
}

/**
 * @brief Mettre un argument entre guillemets selon les règles de CommandLineToArgvW
 */
std::wstring quote(const std::wstring& _argument)
{
    std::wstring result = L"\"";
    size_t backslashes = 0;
    for (const wchar_t ch : _argument) {
        if (ch == L'\\') {
            ++backslashes;
            continue;
        }
        if (ch == L'"') {
            result.append(backslashes * 2 + 1, L'\\');
        } else {
            result.append(backslashes, L'\\');
        }
        backslashes = 0;
        result.push_back(ch);
    }
    result.append(backslashes * 2, L'\\');
    result.push_back(L'"');
    return result;
}

void showError(const std::wstring& _text)
{
    MessageBoxW(nullptr, _text.c_str(), kTitle, MB_OK | MB_ICONWARNING);
}

} // namespace

int WINAPI wWinMain(HINSTANCE, HINSTANCE, PWSTR, int)
{
    int argc = 0;
    LPWSTR* argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    if (argv == nullptr) {
        showError(L"Arguments illisibles.");
        return 1;
    }

    DWORD waitPid = 0;
    std::vector<std::wstring> forwarded;
    for (int i = 1; i < argc; ++i) {
        const std::wstring argument = argv[i];
        if (argument == L"--attendre" && i + 1 < argc) {
            waitPid = static_cast<DWORD>(wcstoul(argv[++i], nullptr, 10));
            continue;
        }
        forwarded.push_back(argument);
    }
    LocalFree(argv);

    //
    // 1. Attendre la fermeture de l'ancienne version (2 minutes au plus)
    //
    if (waitPid != 0) {
        const HANDLE process = OpenProcess(SYNCHRONIZE, FALSE, waitPid);
        if (process != nullptr) {
            const DWORD result = WaitForSingleObject(process, 120 * 1000);
            CloseHandle(process);
            if (result != WAIT_OBJECT_0) {
                showError(L"L'ancienne version de Griffon ne s'est pas fermée.\n\n"
                          L"La nouvelle version n'a pas été ouverte, pour ne pas ouvrir deux "
                          L"fois le même projet. Fermez Griffon puis relancez-le.");
                return 2;
            }
        }
    }

    //
    // 2. Trouver la version la plus récente
    //
    const std::wstring root = launcherDir();
    const std::wstring dir = newestDeployment(root);
    if (dir.empty()) {
        showError(L"Aucune version de Griffon trouvée à côté du lanceur :\n" + root
                  + L"\n\n(dossiers attendus : griffon-app, griffon-app-2, griffon-app-3...)");
        return 3;
    }

    //
    // 3. La démarrer
    //
    const std::wstring exe = dir + L"\\griffon.exe";
    std::wstring commandLine = quote(exe);
    for (const auto& argument : forwarded) {
        commandLine += L" " + quote(argument);
    }

    STARTUPINFOW startupInfo = {};
    startupInfo.cb = sizeof(startupInfo);
    PROCESS_INFORMATION processInfo = {};
    std::vector<wchar_t> mutableCommandLine(commandLine.begin(), commandLine.end());
    mutableCommandLine.push_back(L'\0');
    if (!CreateProcessW(exe.c_str(), mutableCommandLine.data(), nullptr, nullptr, FALSE, 0,
                        nullptr, dir.c_str(), &startupInfo, &processInfo)) {
        showError(L"Impossible de démarrer :\n" + exe);
        return 4;
    }
    CloseHandle(processInfo.hThread);
    CloseHandle(processInfo.hProcess);
    return 0;
}
