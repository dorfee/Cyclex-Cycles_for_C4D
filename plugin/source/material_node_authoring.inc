// SPDX-License-Identifier: GPL-3.0-or-later
// SDK2026.3 assets.h BuiltinAssetLoadersNew + CategoryAssetInterface.
// Built-in categories supplied by this module, alongside its node descriptions:
// "Cyclex" under Cinema's Nodes category, with Blender-style Add-menu subcategories.
// Parent: ASSETMETADATA::Category. Localized names: metadata "strings_<lang>"
// (DataDescriptionDefinition with the net.maxon.object.base.name entry), the
// format GetMetaString reads; a plain NAME string / meta-file Url is ignored for
// builtin assets (checked via MCP). Nothing is written to user prefs.
namespace cinecycles_categories
{
struct Entry { const char* id; const char* parent; const char* name; const char* ru; };
// AssetCategoryNodes (category_asset.h) is the Nodes top-level category.
static const Entry kEntries[] = {
	{ "org.cinecycles.assetcategory.cyclex",         "category@52d8f01357834200aa0dc28f0e61bbb3", "Cyclex",  "Cyclex" },
	{ "org.cinecycles.assetcategory.cyclex.shader",    "org.cinecycles.assetcategory.cyclex",       "Shader", "\xD0\xA8\xD0\xB5\xD0\xB9\xD0\xB4\xD0\xB5\xD1\x80\xD1\x8B" },
	{ "org.cinecycles.assetcategory.cyclex.texture",   "org.cinecycles.assetcategory.cyclex",       "Texture", "\xD0\xA2\xD0\xB5\xD0\xBA\xD1\x81\xD1\x82\xD1\x83\xD1\x80\xD1\x8B" },
	{ "org.cinecycles.assetcategory.cyclex.color",     "org.cinecycles.assetcategory.cyclex",       "Color",  "\xD0\xA6\xD0\xB2\xD0\xB5\xD1\x82" },
	{ "org.cinecycles.assetcategory.cyclex.vector",    "org.cinecycles.assetcategory.cyclex",       "Vector", "\xD0\x92\xD0\xB5\xD0\xBA\xD1\x82\xD0\xBE\xD1\x80" },
	{ "org.cinecycles.assetcategory.cyclex.input",     "org.cinecycles.assetcategory.cyclex",       "Input",  "\xD0\x92\xD0\xB2\xD0\xBE\xD0\xB4" },
	{ "org.cinecycles.assetcategory.cyclex.output",    "org.cinecycles.assetcategory.cyclex",       "Output", "\xD0\x92\xD1\x8B\xD0\xB2\xD0\xBE\xD0\xB4" },
};
// GetMetaString(OBJECT::BASE::NAME, language) reads metadata "strings_<language>"
// (assets.h STRINGS_METADATA_PREFIX): a DataDescriptionDefinition whose entry with
// identifier net.maxon.object.base.name carries the translated string. Verified by
// MCP: a plain NAME string or a meta-file Url on a builtin asset is not used.
static maxon::Result<void> SetName(maxon::DataDictionary& metadata, const char* language, const maxon::String& name)
{
	iferr_scope;
	maxon::DataDescriptionDefinition strings = maxon::DataDescriptionDefinitionClass().Create() iferr_return;
	maxon::DataDescriptionEntry entry;
	entry.Set(maxon::DESCRIPTION::BASE::COMMAND, maxon::DESCRIPTION::BASE::COMMAND.ENUM_ATTRIBUTE) iferr_return;
	entry.Set(maxon::DESCRIPTION::BASE::IDENTIFIER, maxon::InternedId(maxon::OBJECT::BASE::NAME)) iferr_return;
	entry.Set(maxon::DESCRIPTION::STRING::BASE::TRANSLATEDSTRING, name) iferr_return;
	strings.AddEntry(entry) iferr_return;
	maxon::InternedId key;
	key.Init(maxon::String(STRINGS_METADATA_PREFIX) + maxon::String(language)) iferr_return;
	metadata.Set(key, maxon::Data(strings)) iferr_return;
	return maxon::OK;
}
}

MAXON_DECLARATION_REGISTER(maxon::BuiltinAssetLoadersNew, "org.cinecycles.assets.categoryloader")
{
    return maxon::BuiltinAssetLoadersNew::EntryType(
        [](const maxon::Block<const maxon::Id>& types, const maxon::Id& aid,
           maxon::ASSET_FIND_MODE, const maxon::BuiltinAssetReceiver& receiver) -> maxon::Result<maxon::Bool>
        {
            iferr_scope;
            const auto type = maxon::AssetTypes::Category().GetId();
            Bool allowed = types.IsEmpty();
            for (const auto& requested : types) allowed = allowed || requested == type;
            if (!allowed) return true;
            for (const auto& entry : cinecycles_categories::kEntries)
            {
                const maxon::Id category(entry.id);
                if (aid.IsPopulated() && aid != category) continue;
                auto asset = maxon::CategoryAssetInterface::Create() iferr_return;
                // The owning built-in repository supplies its description through
                // receiver; avoid recursively looking it up while it is enumerating.
                asset.SetId(maxon::IdAndVersion(category, maxon::Id("1")), 0, maxon::AssetRepositoryRef()) iferr_return;
                maxon::DataDictionary metadata;
                metadata.Set(maxon::OBJECT::BASE::NAME, maxon::String(entry.name)) iferr_return; // fallback
                metadata.Set(maxon::ASSETMETADATA::Category, maxon::Id(entry.parent)) iferr_return;
                cinecycles_categories::SetName(metadata, "en-US", maxon::String(entry.name)) iferr_return;
                maxon::String ru; ru.SetCString(entry.ru, -1, maxon::STRINGENCODING::UTF8) iferr_return;
                cinecycles_categories::SetName(metadata, "ru-RU", ru) iferr_return;
                const Filename folder = GeGetPluginPath() + "res"_s + "assets"_s + String(entry.id);
                const maxon::Url metaUrl = GeFExist(folder, true) ? cinema::MaxonConvert(folder, MAXONCONVERTMODE::NONE) : maxon::Url();
                const Bool more = receiver(asset, metadata, metaUrl) iferr_return;
                if (!more) return false;
            }
            return true;
        });
}
