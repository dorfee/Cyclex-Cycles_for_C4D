// SPDX-License-Identifier: GPL-3.0-or-later
// Native typed graph token; the actual descriptor is read from UV Context's
// ports by the main-thread adapter. Maxon datatype/DescribeIO APIs are reused.
struct UvContextToken
{
 maxon::Int32 version = 1;
 Bool operator ==(const UvContextToken& b) const { return version == b.version; }
 Bool operator <(const UvContextToken& b) const { return version < b.version; }
 maxon::HashInt GetHashCode() const { return maxon::DefaultCompare::GetHashCode(version); }
 static maxon::Result<void> DescribeIO(const maxon::DataSerializeInterface& stream);
};
MAXON_DATATYPE_LOCAL(UvContextToken, "org.cinecycles.datatype.uvcontext");
maxon::Result<void> UvContextToken::DescribeIO(const maxon::DataSerializeInterface& stream)
{
 iferr_scope;
 PrepareDescribe(stream, UvContextToken);
 Describe("version", version, maxon::Int32, maxon::DESCRIBEFLAGS::NONE) iferr_return;
 return maxon::OK;
}

// Connection-only shader token. Closures stay in the portable graph and Cycles;
// no SDK evaluation of a render closure is requested.
struct ShaderToken
{
 maxon::Int32 version = 1;
 Bool operator ==(const ShaderToken& b) const { return version == b.version; }
 Bool operator <(const ShaderToken& b) const { return version < b.version; }
 maxon::HashInt GetHashCode() const { return maxon::DefaultCompare::GetHashCode(version); }
 static maxon::Result<void> DescribeIO(const maxon::DataSerializeInterface& stream);
};
MAXON_DATATYPE_LOCAL(ShaderToken, "org.cinecycles.datatype.shader");
maxon::Result<void> ShaderToken::DescribeIO(const maxon::DataSerializeInterface& stream)
{
 iferr_scope;
 PrepareDescribe(stream, ShaderToken);
 Describe("version", version, maxon::Int32, maxon::DESCRIBEFLAGS::NONE) iferr_return;
 return maxon::OK;
}
