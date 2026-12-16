// SPDX-License-Identifier: GPL-3.0-or-later
// Send Diagnostics: an anonymous report that the user sends from About Cyclex after seeing what
// it contains. Numbers only: hardware and versions from Application::GetMachineInfo() (no computer
// name, user name or machine identifier), graphics adapters with VRAM and driver (DXGI on Windows),
// the device of the last worker run, the package lines of VERSION.txt and the newest IPR trace
// CSV with the view-pointer column zeroed. No scene, object names, paths or capture logs.
// Transport: HTTPS POST through maxon::Url (form field "report" = JSON); the server answers with a
// report ID ("CX-" + hex) that the user passes on.

// Windows types for diagnostic_file.h; undef_win_macros.h clears DELETE/GetMessage before the Maxon
// headers (network_url.h declares HTTPMETHOD::DELETE).
#if defined(_WIN32)
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <dxgi.h>
#include "maxon/utilities/undef_win_macros.h"
#endif
#include <stdio.h>
#include "c4d.h"
#include "maxon/application.h"
#include "maxon/iobrowse.h"
#include "maxon/machineinfo.h"
#include "maxon/network_url.h"
#include "maxon/url.h"
#include "build_version.h"
#include "diagnostic_file.h"
#include "diagnostics_report.h"
#include "../../shared/build_identity.h"
#include "../../shared/gpu_backend.h"

namespace cinecycles::report
{
using namespace cinema;
namespace
{
constexpr const Char kEndpoint[] = "https://cyclex.tech/api/report";
constexpr Int kMaxTraceBytes = 2 * 1024 * 1024; // last part of the newest trace
constexpr Int kTraceViewColumn = 4;              // "view": a pointer value, never sent

// Byte buffer for the JSON document and the url-encoded body.
class Bytes
{
public:
	Bool ok = true;
	maxon::BaseArray<Char> data;

	void Add(const Char* text, Int count)
	{
		if (!ok || count <= 0)
			return;
		iferr_scope_handler
		{
			ok = false;
			return;
		};
		data.Append(maxon::Block<const Char>(text, count)) iferr_return;
	}
	void Add(const Char* text)
	{
		Int count = 0;
		while (text[count])
			++count;
		Add(text, count);
	}
	void AddChar(Char c) { Add(&c, 1); }
	// Closes an object/array whose last field left a trailing comma.
	void Close(Char c)
	{
		const Int count = data.GetCount();
		if (ok && count > 0 && data[count - 1] == ',')
			data[count - 1] = c;
		else
			AddChar(c);
	}
};

void AddJsonString(Bytes& out, const Char* text, Int count)
{
	static const Char hex[] = "0123456789abcdef";
	out.AddChar('"');
	for (Int i = 0; i < count; ++i)
	{
		const Char c = text[i];
		if (c == '"' || c == '\\')
		{
			out.AddChar('\\');
			out.AddChar(c);
		}
		else if (c == '\n')
			out.Add("\\n");
		else if (c == '\r')
			out.Add("\\r");
		else if (c == '\t')
			out.Add("\\t");
		else if (UChar(c) < 0x20)
		{
			const Char escaped[6] = { '\\', 'u', '0', '0', hex[(UChar(c) >> 4) & 15], hex[UChar(c) & 15] };
			out.Add(escaped, 6);
		}
		else
			out.AddChar(c);
	}
	out.AddChar('"');
}

void AddJsonString(Bytes& out, const String& text)
{
	iferr_scope_handler
	{
		out.ok = false;
		return;
	};
	const maxon::BaseArray<Char> utf8 = static_cast<const maxon::String&>(text).GetCString() iferr_return;
	AddJsonString(out, utf8.GetFirst(), utf8.GetCount());
}

void AddField(Bytes& out, const Char* key, const String& value)
{
	out.AddChar('"');
	out.Add(key);
	out.Add("\":");
	AddJsonString(out, value);
	out.AddChar(',');
}

void AddNumber(Bytes& out, const Char* key, Int64 value)
{
	Char number[32]{};
	const int size = snprintf(number, sizeof(number), "%lld", (long long)value);
	out.AddChar('"');
	out.Add(key);
	out.Add("\":");
	out.Add(number, size > 0 ? Int(size) : 0);
	out.AddChar(',');
}

void AddBool(Bytes& out, const Char* key, Bool value)
{
	out.AddChar('"');
	out.Add(key);
	out.Add(value ? "\":true," : "\":false,");
}

// Newest Cyclex-IPR-<pid>-<ms>.csv in the diagnostics directory (largest <ms>).
maxon::Url NewestTrace(String& name)
{
	maxon::Url newest;
	Int64 newestMs = -1;
	const String directory = diagnostics::TempDirectory();
	if (directory.IsEmpty())
		return newest;
	const maxon::Url folder = MaxonConvert(Filename(directory), MAXONCONVERTMODE::NONE);
	iferr_scope_handler
	{
		return newest;
	};
	for (const auto& it : folder.GetBrowseIterator(maxon::GETBROWSEITERATORFLAGS::NONE))
	{
		const maxon::IoBrowseRef& entry = (it) iferr_return;
		const maxon::Url path = entry.GetCurrentPath();
		const String file = path.GetName();
		if (!file.StartsWith("Cyclex-IPR-"_s) || !file.EndsWith(".csv"_s))
			continue;
		const Int stemEnd = file.GetLength() - 4;
		Int dash = stemEnd;
		while (dash > 0 && file[dash - 1] != '-')
			--dash;
		Int64 ms = 0;
		Bool digits = dash < stemEnd;
		for (Int i = dash; digits && i < stemEnd; ++i)
		{
			const Utf32Char c = file[i];
			digits = c >= '0' && c <= '9';
			ms = ms * 10 + Int64(c - '0');
		}
		if (digits && ms > newestMs)
		{
			newestMs = ms;
			newest = path;
			name = file;
		}
	}
	return newest;
}

// Trace CSV text: the header and the last kMaxTraceBytes of rows, view column replaced by 0.
Bool ReadTrace(const maxon::Url& path, Bytes& csv, Bool& truncated)
{
	iferr_scope_handler
	{
		return false;
	};
	maxon::BaseArray<Char> raw;
	const maxon::InputStreamRef stream = path.OpenInputStream() iferr_return;
	Char chunk[65536];
	for (;;)
	{
		const Int received = stream.ReadEOS(maxon::ToBlock<maxon::Byte>(reinterpret_cast<maxon::Byte*>(chunk), Int(sizeof(chunk)))) iferr_return;
		if (received <= 0)
			break;
		raw.Append(maxon::Block<const Char>(chunk, received)) iferr_return;
	}
	stream.Close() iferr_ignore("read-only stream");
	const Int total = raw.GetCount();
	Int headerEnd = 0;
	while (headerEnd < total && raw[headerEnd] != '\n')
		++headerEnd;
	if (headerEnd < total)
		++headerEnd;
	Int rowsStart = headerEnd;
	truncated = total - headerEnd > kMaxTraceBytes;
	if (truncated)
	{
		rowsStart = total - kMaxTraceBytes;
		while (rowsStart < total && raw[rowsStart - 1] != '\n')
			++rowsStart;
	}
	csv.Add(raw.GetFirst(), headerEnd);
	Int column = 0;
	for (Int i = rowsStart; i < total; ++i)
	{
		const Char c = raw[i];
		if (c == '\n')
			column = 0;
		else if (c == ',')
			++column;
		else if (column == kTraceViewColumn)
		{
			// Emit a single 0 for the whole field.
			if (raw[i - 1] == ',')
				csv.AddChar('0');
			continue;
		}
		csv.AddChar(c);
	}
	return csv.ok;
}

void AddMachineInfo(Bytes& out)
{
	const maxon::DataDictionary info = maxon::Application::GetMachineInfo();
	AddField(out, "cpu", info.Get(maxon::MACHINEINFO::PROCESSORNAME, String()));
	AddField(out, "cpu_type", info.Get(maxon::MACHINEINFO::PROCESSORTYPE, String()));
	AddNumber(out, "cpu_base_mhz", Int64(info.Get(maxon::MACHINEINFO::PROCESSORFREQMHZ, maxon::Float64(0))));
	AddNumber(out, "cpu_threads", info.Get(maxon::MACHINEINFO::NUMBEROFPROCESSORS, Int32(0)));
	AddNumber(out, "cpu_cores", info.Get(maxon::MACHINEINFO::NUMBEROFPHYSICALCORES, Int32(0)));
	AddBool(out, "cpu_avx", info.Get(maxon::MACHINEINFO::SUPPORTAVX, false));
	AddBool(out, "cpu_avx2", info.Get(maxon::MACHINEINFO::SUPPORTAVX2, false));
	AddBool(out, "cpu_fma", info.Get(maxon::MACHINEINFO::SUPPORTFMA, false));
	AddNumber(out, "memory_bytes", Int64(info.Get(maxon::MACHINEINFO::PHYSICALMEMORY, maxon::BytesValue())));
	AddField(out, "display_device", info.Get(maxon::MACHINEINFO::DISPLAYDEVICE, String()));
	AddField(out, "os", info.Get(maxon::MACHINEINFO::OSVERSION, String()));
	AddNumber(out, "os_build", Int64(info.Get(maxon::MACHINEINFO::OSBUILDNUMBER, Int(0))));
}

String Utf8(const Char* text, int size)
{
	String value;
	if (size > 0)
		value.SetCString(text, Int(size), STRINGENCODING::UTF8);
	return value;
}

// Every hardware graphics adapter (laptops usually have two): name, PCI vendor, dedicated VRAM and
// driver version. Windows: DXGI (dxgi.dll loaded at run time, no link change). macOS: the GPU the
// worker used is in "worker" below; no separate list.
void AddGpus(Bytes& out)
{
	out.Add("\"gpus\":[");
#if defined(_WIN32)
	using CreateFactory = HRESULT(WINAPI*)(REFIID, void**);
	const HMODULE dxgi = LoadLibraryW(L"dxgi.dll");
	const CreateFactory create = dxgi ? reinterpret_cast<CreateFactory>(reinterpret_cast<void*>(GetProcAddress(dxgi, "CreateDXGIFactory1"))) : nullptr;
	IDXGIFactory1* factory = nullptr;
	if (create && SUCCEEDED(create(__uuidof(IDXGIFactory1), reinterpret_cast<void**>(&factory))) && factory)
	{
		IDXGIAdapter1* adapter = nullptr;
		for (UINT index = 0; factory->EnumAdapters1(index, &adapter) != DXGI_ERROR_NOT_FOUND; ++index)
		{
			if (!adapter)
				continue;
			DXGI_ADAPTER_DESC1 desc{};
			if (SUCCEEDED(adapter->GetDesc1(&desc)) && !(desc.Flags & DXGI_ADAPTER_FLAG_SOFTWARE))
			{
				out.AddChar('{');
				AddField(out, "name", String(reinterpret_cast<const maxon::Utf16Char*>(desc.Description)));
				AddNumber(out, "vendor_id", Int64(desc.VendorId));
				AddNumber(out, "vram_bytes", Int64(desc.DedicatedVideoMemory));
				LARGE_INTEGER umd{};
				if (SUCCEEDED(adapter->CheckInterfaceSupport(__uuidof(IDXGIDevice), &umd)))
				{
					const UInt32 high = UInt32(umd.HighPart), low = UInt32(umd.LowPart);
					Char version[48]{};
					const int size = snprintf(version, sizeof(version), "%u.%u.%u.%u", high >> 16, high & 0xFFFF, low >> 16, low & 0xFFFF);
					AddField(out, "driver", Utf8(version, size));
					// NVIDIA's public number is the last five digits: 32.0.15.9144 -> 591.44.
					if (desc.VendorId == 0x10DE)
					{
						const UInt32 number = ((low >> 16) % 10) * 10000 + (low & 0xFFFF);
						const int nvSize = snprintf(version, sizeof(version), "%u.%02u", number / 100, number % 100);
						AddField(out, "nvidia_driver", Utf8(version, nvSize));
					}
				}
				out.Close('}');
				out.AddChar(',');
			}
			adapter->Release();
			adapter = nullptr;
		}
		factory->Release();
	}
	if (dxgi)
		FreeLibrary(dxgi);
#endif
	out.Close(']');
	out.AddChar(',');
}

// Value of "key": in a flat JSON text written by the worker (string unescaped minimally, or the
// raw token for numbers/booleans/null). Empty when absent.
String JsonValue(const maxon::BaseArray<Char>& text, const Char* key)
{
	Int keyLength = 0;
	while (key[keyLength])
		++keyLength;
	const Int count = text.GetCount();
	for (Int i = 0; i + keyLength + 3 < count; ++i)
	{
		if (text[i] != '"')
			continue;
		Int k = 0;
		while (k < keyLength && text[i + 1 + k] == key[k])
			++k;
		if (k != keyLength || text[i + 1 + k] != '"' || text[i + 2 + k] != ':')
			continue;
		Int start = i + 3 + k, end = start;
		if (start >= count)
			return String();
		if (text[start] == '"')
		{
			++start;
			end = start;
			while (end < count && text[end] != '"')
				end += text[end] == '\\' ? 2 : 1;
		}
		else
			while (end < count && text[end] != ',' && text[end] != '}')
				++end;
		if (end > count)
			end = count;
		String value;
		value.SetCString(text.GetFirst() + start, end - start, STRINGENCODING::UTF8);
		return value;
	}
	return String();
}

// The device the worker actually rendered on (or failed to open), from the newest
// Cinecycles-worker-fault-*.json it leaves at every shutdown or error: backend, device name,
// driver, VRAM, error code. The error text and trace history are not sent (they can hold paths).
void AddWorkerInfo(Bytes& out)
{
	const String directory = diagnostics::TempDirectory();
	if (directory.IsEmpty())
		return;
	maxon::Url newest;
	maxon::UniversalDateTime newestTime;
	{
		iferr_scope_handler
		{
			return;
		};
		const maxon::Url folder = MaxonConvert(Filename(directory), MAXONCONVERTMODE::NONE);
		for (const auto& it : folder.GetBrowseIterator(maxon::GETBROWSEITERATORFLAGS::NONE))
		{
			const maxon::IoBrowseRef& entry = (it) iferr_return;
			const String file = entry.GetCurrentPath().GetName();
			if (!file.StartsWith("Cinecycles-worker-fault-"_s) || !file.EndsWith(".json"_s))
				continue;
			const maxon::UniversalDateTime modified = entry.IoGetTime(maxon::IOTIMEMODE::MODIFIED) iferr_return;
			if (newest.IsEmpty() || newestTime < modified)
			{
				newest = entry.GetCurrentPath();
				newestTime = modified;
			}
		}
	}
	if (newest.IsEmpty())
		return;
	maxon::BaseArray<Char> text;
	{
		iferr_scope_handler
		{
			return;
		};
		const maxon::InputStreamRef stream = newest.OpenInputStream() iferr_return;
		Char chunk[16384];
		for (;;)
		{
			const Int received = stream.ReadEOS(maxon::ToBlock<maxon::Byte>(reinterpret_cast<maxon::Byte*>(chunk), Int(sizeof(chunk)))) iferr_return;
			if (received <= 0 || text.GetCount() > 4 * 1024 * 1024)
				break;
			text.Append(maxon::Block<const Char>(chunk, received)) iferr_return;
		}
		stream.Close() iferr_ignore("read-only stream");
	}
	out.Add("\"worker\":{");
	AddField(out, "utc", JsonValue(text, "utc"));
	AddField(out, "backend", JsonValue(text, "backend"));
	AddField(out, "device", JsonValue(text, "device"));
	AddField(out, "pci_bus_id", JsonValue(text, "pci_bus_id"));
	AddField(out, "driver", JsonValue(text, "driver"));
	AddField(out, "vram_total_bytes", JsonValue(text, "total_bytes"));
	AddField(out, "error_code", JsonValue(text, "code"));
	AddField(out, "device_failed", JsonValue(text, "device_failed"));
	out.Close('}');
	out.AddChar(',');
}

void AddFormEncoded(Bytes& out, const Bytes& text)
{
	static const Char hex[] = "0123456789ABCDEF";
	for (const Char c : text.data)
	{
		const UChar u = UChar(c);
		if ((u >= 'A' && u <= 'Z') || (u >= 'a' && u <= 'z') || (u >= '0' && u <= '9') || u == '-' || u == '_' || u == '.' || u == '~')
			out.AddChar(c);
		else
		{
			const Char escaped[3] = { '%', hex[u >> 4], hex[u & 15] };
			out.Add(escaped, 3);
		}
	}
}
} // namespace

String Summary()
{
	String traceName;
	const maxon::Url trace = NewestTrace(traceName);
	String text = "Cyclex will send an anonymous diagnostics report to cyclex.tech:\n\n"
		"- processor, memory, operating system, graphics cards (name, video memory, driver)\n"
		"- the GPU, driver and error code of the last Cyclex render process\n"
		"- Cyclex, Cycles and Cinema 4D versions\n"_s;
	if (trace.IsEmpty())
		text += "- no IPR trace (render in the Cyclex IPR window first, then press Stop)\n"_s;
	else
		text += String("- the newest IPR trace: ") + traceName + String(" (timings and counters only)\n");
	text += "\nNo scene, object or material names, file paths, user or computer name are sent.\n"
		"Sending may take a few seconds. Send it now?"_s;
	return text;
}

Bool Send(const String* versionLines, Int32 versionCount, String& reportId, String& error)
{
	Bytes json;
	json.Add("{\"schema\":\"cyclex-diagnostics/1\",");
	AddField(json, "cycles", String(CINECYCLES_CYCLES_SHA));
	AddField(json, "gpu_backend", String(cinecycles::backend::kGpuName));
	AddNumber(json, "c4d_version", GetC4DVersion());
	json.Add("\"package\":[");
	for (Int32 i = 0; i < versionCount; ++i)
	{
		if (i)
			json.AddChar(',');
		AddJsonString(json, versionLines[i]);
	}
	json.Add("],");
	AddMachineInfo(json);
	AddGpus(json);
	AddWorkerInfo(json);
	String traceName;
	const maxon::Url trace = NewestTrace(traceName);
	Bytes csv;
	Bool truncated = false;
	if (!trace.IsEmpty() && ReadTrace(trace, csv, truncated))
	{
		AddField(json, "trace_name", traceName);
		AddBool(json, "trace_truncated", truncated);
		json.Add("\"trace_csv\":");
		AddJsonString(json, csv.data.GetFirst(), csv.data.GetCount());
	}
	else
		json.Add("\"trace_csv\":null");
	json.AddChar('}');

	Bytes body;
	body.Add("report=");
	AddFormEncoded(body, json);
	if (!json.ok || !csv.ok || !body.ok)
	{
		error = "Out of memory while preparing the report."_s;
		return false;
	}

	iferr_scope_handler
	{
		error = String("Could not send the report: ") + String(err.GetMessage());
		return false;
	};
	maxon::Url url{maxon::String(kEndpoint)};
	url.Set(maxon::URLFLAGS::HTTP_POSTMETHOD, maxon::HTTPMETHOD::POST) iferr_return;
	url.Set(maxon::URLFLAGS::HTTP_POSTDATA, maxon::CString(body.data.GetFirst(), body.data.GetCount())) iferr_return;
	const maxon::InputStreamRef response = url.OpenInputStream() iferr_return;
	Char answer[128]{};
	const Int received = response.ReadEOS(maxon::ToBlock<maxon::Byte>(reinterpret_cast<maxon::Byte*>(answer), Int(sizeof(answer)) - 1)) iferr_return;
	response.Close() iferr_ignore("response read");
	Int length = 0;
	while (length < received && answer[length] != '\r' && answer[length] != '\n')
		++length;
	String id;
	id.SetCString(answer, length, STRINGENCODING::UTF8);
	if (!id.StartsWith("CX-"_s))
	{
		error = "The server did not return a report ID."_s;
		return false;
	}
	reportId = id;
	return true;
}
} // namespace cinecycles::report
