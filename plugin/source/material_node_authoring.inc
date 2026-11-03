// SPDX-License-Identifier: GPL-3.0-or-later
// SDK2026.3 assets.h BuiltinAssetLoadersNew + CategoryAssetInterface.
// A built-in category supplied by this module, alongside its node descriptions.
// The loader establishes the identity of its own built-in asset; it neither
// stores assets in user prefs nor rewrites any existing category.
MAXON_DECLARATION_REGISTER(maxon::BuiltinAssetLoadersNew, "org.cinecycles.assets.categoryloader")
{
    return maxon::BuiltinAssetLoadersNew::EntryType(
        [](const maxon::Block<const maxon::Id>& types, const maxon::Id& aid,
           maxon::ASSET_FIND_MODE, const maxon::BuiltinAssetReceiver& receiver) -> maxon::Result<maxon::Bool>
        {
            iferr_scope;
            const maxon::Id category("org.cinecycles.assetcategory.cyclex");
            if (aid.IsPopulated() && aid != category) return true;
            const auto type = maxon::AssetTypes::Category().GetId();
            Bool allowed = types.IsEmpty();
            for (const auto& requested : types) allowed = allowed || requested == type;
            if (!allowed) return true;
            auto asset = maxon::CategoryAssetInterface::Create() iferr_return;
            // The owning built-in repository supplies its description through
            // receiver; avoid recursively looking it up while it is enumerating.
            asset.SetId(maxon::IdAndVersion(category, maxon::Id("1")), 0, maxon::AssetRepositoryRef()) iferr_return;
            maxon::DataDictionary metadata;
            metadata.Set(maxon::OBJECT::BASE::NAME, "Cyclex"_s) iferr_return;
            return receiver(asset, metadata, maxon::Url());
        });
}
