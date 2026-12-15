// SPDX-License-Identifier: GPL-3.0-or-later
#pragma once
// OCIO display / view / colour-space names for the Render Settings dropdowns. Loading a config
// costs a scratch document; descriptions are rebuilt often, so the names are cached per
// config path + document colour state + display (OCIO views belong to a display).
#include "preview_display.h"
#include "maxon/spinlock.h"
namespace cinecycles::presentation {
struct OcioNames {
 Bool ocio=false;
 maxon::BaseArray<String> displays,views,spaces;
 String render,display,view; // active names: render space, the display, that display's default view
};
namespace detail {
struct NamesEntry {UInt64 key=0;OcioNames names;};
inline maxon::Spinlock& NamesLock(){static maxon::Spinlock lock;return lock;}
inline maxon::BaseArray<NamesEntry>& NamesCache(){static maxon::BaseArray<NamesEntry> cache;return cache;}
inline maxon::Result<void> LoadNames(BaseDocument* doc,const Options& o,OcioNames& out) {
 iferr_scope;
 Options probe=o;probe.display=true;probe.viewName=String(); // the view does not change the lists
 AutoAlloc<BaseDocument> scratch;
 if(!scratch)return maxon::OutOfMemoryError(MAXON_SOURCE_LOCATION);
 iferr(Configure(doc,probe,scratch)) { // a display missing from this config: list its defaults
  probe.displayName=String();
  Configure(doc,probe,scratch) iferr_return;
 }
 if(scratch->GetDataInstanceRef().GetInt32(DOCUMENT_COLOR_MANAGEMENT)!=DOCUMENT_COLOR_MANAGEMENT_OCIO)return maxon::OK;
 out.ocio=true;
 {maxon::CString r,d,v,t;scratch->GetActiveOcioColorSpacesNames(r,d,v,t);out.render=String(r);out.display=String(d);out.view=String(v);}
 for(const auto& n:scratch->GetOcioDisplayColorSpaceNames()){out.displays.Append(String(n)) iferr_return;}
 for(const auto& n:scratch->GetOcioViewTransformNames()){out.views.Append(String(n)) iferr_return;}
 for(const auto& n:scratch->GetOcioRenderingColorSpaceNames()){out.spaces.Append(String(n)) iferr_return;}
 return maxon::OK;
}
}
// Names for o.config (empty = the document's) and o.displayName (empty = its default display).
// On any error the lists are empty (the dropdowns then show only their fixed entries).
inline OcioNames Names(BaseDocument* doc,const Options& o) {
 OcioNames result;
 if(!doc)return result;
 const UInt64 key=(DocumentStamp(doc)*1099511628211ull)^UInt64(o.config.GetString().GetHashCode())^(UInt64(o.displayName.GetHashCode())<<1);
 {
  maxon::ScopedLock guard(detail::NamesLock());
  for(const auto& e:detail::NamesCache())if(e.key==key){
   result.ocio=e.names.ocio;result.render=e.names.render;result.display=e.names.display;result.view=e.names.view;
   iferr(result.displays.CopyFrom(e.names.displays))return OcioNames();
   iferr(result.views.CopyFrom(e.names.views))return OcioNames();
   iferr(result.spaces.CopyFrom(e.names.spaces))return OcioNames();
   return result;
  }
 }
 iferr(detail::LoadNames(doc,o,result))return OcioNames();
 maxon::ScopedLock guard(detail::NamesLock());
 auto& cache=detail::NamesCache();
 if(cache.GetCount()>=16)cache.Reset(); // a handful of configs/displays per session
 iferr(cache.Append(detail::NamesEntry())) return result;
 auto& entry=cache[cache.GetCount()-1];
 entry.key=key;entry.names.ocio=result.ocio;entry.names.render=result.render;entry.names.display=result.display;entry.names.view=result.view;
 iferr(entry.names.displays.CopyFrom(result.displays)) {}
 iferr(entry.names.views.CopyFrom(result.views)) {}
 iferr(entry.names.spaces.CopyFrom(result.spaces)) {}
 return result;
}
inline Int32 IndexOf(const maxon::BaseArray<String>& list,const String& name) {
 for(Int i=0;i<list.GetCount();++i)if(list[i]==name)return Int32(i);
 return NOTOK;
}
}
