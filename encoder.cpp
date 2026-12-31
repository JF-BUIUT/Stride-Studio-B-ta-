#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <commdlg.h>
#include <shellapi.h>
#include <filesystem>
#include <fstream>
#include <stdexcept>
#include <vector>
using namespace std;
namespace fs=filesystem;
extern bool english;
int askSave(void* window){
 int answer=MessageBoxW(HWND(window),english?L"Save changes before closing?":L"Enregistrer les modifications avant de quitter ?",L"Stride Studio",MB_YESNOCANCEL|MB_ICONWARNING);
 return answer==IDYES?1:answer==IDNO?0:-1;
}
// Command line in UTF-8: argv loses accents on Windows.
vector<string> arguments(){
 int n=0;LPWSTR* list=CommandLineToArgvW(GetCommandLineW(),&n);vector<string> out;
 for(int i=0;i<n;i++)out.push_back(fs::path(list[i]).u8string());
 LocalFree(list);return out;
}
// Path chosen by the user, or nothing.
string askFile(void* window,bool saving,string name){
 wstring path=fs::u8path(name=="<rig>"?"":name).wstring();path.resize(1024);
 const wstring start=fs::absolute(saving?"exports":"Animations").wstring();
 OPENFILENAMEW box{};box.lStructSize=sizeof(box);box.hwndOwner=HWND(window);box.lpstrFile=path.data();box.nMaxFile=1024;
 box.lpstrInitialDir=start.c_str();box.lpstrDefExt=L"stride";box.Flags=OFN_NOCHANGEDIR|(saving?OFN_OVERWRITEPROMPT:OFN_FILEMUSTEXIST);
 box.lpstrFilter=name=="<rig>"?L"FBX / OBJ / GLB\0*.fbx;*.obj;*.glb\0":english?(saving?L"Stride project\0*.stride\0":L"Project or animation\0*.stride;*.fbx\0"):saving?L"Projet Stride\0*.stride\0":L"Projet ou animation\0*.stride;*.fbx\0";
 if(!(saving?GetSaveFileNameW(&box):GetOpenFileNameW(&box)))return "";
 return fs::path(path.c_str()).u8string();
}
void reveal(string path){ShellExecuteW(nullptr,nullptr,L"explorer.exe",(L"/select,\""+fs::u8path(path).wstring()+L"\"").c_str(),nullptr,SW_SHOW);}
void runBlender(const fs::path& input,const fs::path& output,bool rig);
void encodePlayer(const fs::path& input,const fs::path& output){runBlender(input,output,false);}
void runBlender(const fs::path& input,const fs::path& output,bool rig){
 ifstream config("blender.path");
 string line;
 getline(config,line);
 if(line.rfind("\xef\xbb\xbf",0)==0)line.erase(0,3);
 wstring blender=fs::u8path(line).wstring();
 if(blender.empty()||!fs::is_regular_file(blender))
    throw runtime_error("Indiquer le chemin absolu de blender.exe dans blender.path");
 auto quote=[](fs::path p){return L"\""+fs::absolute(p).wstring()+L"\"";};
 wstring cmd=quote(blender)+L" -b --factory-startup --disable-autoexec --python-exit-code 1 --python "+
                  quote(rig?"auto_rig.py":"player_export.py")+L" -- "+quote(input)+L" "+quote(output);
 STARTUPINFOW si{};si.cb=sizeof(si);PROCESS_INFORMATION pi{};
 if(!CreateProcessW(blender.c_str(),cmd.data(),nullptr,nullptr,FALSE,CREATE_NO_WINDOW,nullptr,nullptr,&si,&pi))
    throw runtime_error("Impossible de lancer Blender");
 CloseHandle(pi.hThread);
 if(WaitForSingleObject(pi.hProcess,600000)==WAIT_TIMEOUT){TerminateProcess(pi.hProcess,1);WaitForSingleObject(pi.hProcess,INFINITE);}
 DWORD exitCode=1;GetExitCodeProcess(pi.hProcess,&exitCode);CloseHandle(pi.hProcess);
 if(exitCode!=0||!fs::exists(output))throw runtime_error("Échec de l'export FBX par Blender");
}
