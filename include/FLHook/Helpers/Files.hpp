#pragma once

#include <FLHook/FLCore.hpp>

#include <cstdio>
#include <string>
#include <variant>

DLL BOOL FileExists(LPCTSTR szPath);
DLL std::string GetUserFilePath(const std::variant<uint, std::wstring>& player, const std::string& scExtension);

// Reading and writing single values of INI files
DLL std::string IniGetS(const std::string& scFile, const std::string& scApp, const std::string& scKey, const std::string& scDefault);
DLL int IniGetI(const std::string& scFile, const std::string& scApp, const std::string& scKey, int iDefault);
DLL bool IniGetB(const std::string& scFile, const std::string& scApp, const std::string& scKey, bool bDefault);
DLL void IniWrite(const std::string& scFile, const std::string& scApp, const std::string& scKey, const std::string& scValue);
DLL void IniDelSection(const std::string& scFile, const std::string& scApp);
DLL void IniDelete(const std::string& scFile, const std::string& scApp, const std::string& scKey);
DLL void IniWriteW(const std::string& scFile, const std::string& scApp, const std::string& scKey, const std::wstring& wscValue);
DLL std::wstring IniGetWS(const std::string& scFile, const std::string& scApp, const std::string& scKey, const std::wstring& wscDefault);
DLL float IniGetF(const std::string& scFile, const std::string& scApp, const std::string& scKey, float fDefault);
DLL void ini_write_wstring(FILE* file, const std::string& parmname, const std::wstring& in);
DLL void ini_get_wstring(INI_Reader& ini, std::wstring& wscValue);
