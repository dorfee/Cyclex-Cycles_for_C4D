// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// Main-thread diagnostic sidecars (IPR trace CSV, capture log, automation dumps).
// UTF-8 String paths at the boundary; Win32 keeps the original CreateFileW/
// GetTempPathW behaviour, POSIX uses open/write and $TMPDIR. Not for frames/IPC.
#include "c4d.h"
#if !defined(_WIN32)
#include <errno.h>
#include <fcntl.h>
#include <stdlib.h>
#include <unistd.h>
#include <stdio.h>
#include <sys/stat.h>
#endif

namespace cinecycles::diagnostics {
using namespace cinema;

class File {
#if defined(_WIN32)
 HANDLE _file=INVALID_HANDLE_VALUE;
#else
 int _file=-1;
#endif
public:
 File()=default;
 File(const File&)=delete;
 File& operator=(const File&)=delete;
 ~File() {Close();}
 // exclusive=true fails if the path already exists (CREATE_NEW / O_EXCL).
 Bool Open(const String& path,Bool exclusive) {
  Close();
#if defined(_WIN32)
  iferr_scope_handler {return false;};
  maxon::Utf16CharBuffer wide;
  path.GetUtf16(wide) iferr_return;
  wide.Append(maxon::Utf16Char(0)) iferr_return;
  _file=CreateFileW(reinterpret_cast<const wchar_t*>(wide.GetFirst()),GENERIC_WRITE,FILE_SHARE_READ,nullptr,
   exclusive?CREATE_NEW:CREATE_ALWAYS,FILE_ATTRIBUTE_NORMAL,nullptr);
  return _file!=INVALID_HANDLE_VALUE;
#else
  Char* utf8=path.GetCStringCopy(STRINGENCODING::UTF8);
  if(!utf8)return false;
  _file=open(utf8,O_WRONLY|O_CREAT|O_CLOEXEC|(exclusive?O_EXCL:O_TRUNC),0644);
  DeleteMem(utf8);
  return _file>=0;
#endif
 }
 Bool Write(const void* data,Int size) {
  if(size<0)return false;
  const char* bytes=static_cast<const char*>(data);
#if defined(_WIN32)
  if(_file==INVALID_HANDLE_VALUE)return false;
  while(size>0) {
   const DWORD chunk=DWORD(size>0x40000000?0x40000000:size);DWORD written=0;
   if(!WriteFile(_file,bytes,chunk,&written,nullptr)||written==0)return false;
   bytes+=written;size-=Int(written);
  }
#else
  if(_file<0)return false;
  while(size>0) {
   const ssize_t written=write(_file,bytes,size_t(size));
   if(written<0) {if(errno==EINTR)continue;return false;}
   if(written==0)return false;
   bytes+=written;size-=Int(written);
  }
#endif
  return true;
 }
 Bool Flush() {
#if defined(_WIN32)
  return _file!=INVALID_HANDLE_VALUE && FlushFileBuffers(_file)!=FALSE;
#else
  return _file>=0 && fsync(_file)==0;
#endif
 }
 Bool IsOpen() const {
#if defined(_WIN32)
  return _file!=INVALID_HANDLE_VALUE;
#else
  return _file>=0;
#endif
 }
 void Close() {
#if defined(_WIN32)
  if(_file!=INVALID_HANDLE_VALUE)CloseHandle(_file);
  _file=INVALID_HANDLE_VALUE;
#else
  if(_file>=0)close(_file);
  _file=-1;
#endif
 }
};

// Diagnostics directory with a trailing separator; empty on failure.
// Windows: per-user Temp (unchanged). macOS: ~/Library/Logs/Cyclex (standard log
// location, visible in Console.app). Other POSIX: $TMPDIR.
inline String TempDirectory() {
#if defined(_WIN32)
 wchar_t temp[MAX_PATH]{};
 const DWORD length=GetTempPathW(MAX_PATH,temp);
 if(!length||length>=MAX_PATH)return String();
 return String(reinterpret_cast<const maxon::Utf16Char*>(temp));
#elif defined(__APPLE__)
 const char* home=getenv("HOME");
 if(!home || home[0]!='/')return String();
 char path[4096]{};
 if(snprintf(path,sizeof(path),"%s/Library/Logs/Cyclex",home)<=0)return String();
 if(mkdir(path,0700)!=0 && errno!=EEXIST)return String();
 String result;
 result.SetCString(path,-1,STRINGENCODING::UTF8);
 result+=String("/");
 return result;
#else
 const char* env=getenv("TMPDIR");
 String result;
 result.SetCString(env&&env[0]?env:"/tmp",-1,STRINGENCODING::UTF8);
 if(!result.IsEmpty()&&result[result.GetLength()-1]!='/')result+="/"_s;
 return result;
#endif
}
}
