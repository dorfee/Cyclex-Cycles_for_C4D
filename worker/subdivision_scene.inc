// SPDX-License-Identifier: GPL-3.0-or-later
// G3b: Cycles adaptive subdivision (Mesh field 7, shared/subdivision_wire.h). Included in
// DeltaScene. The triangle path of Mesh() builds the mesh as usual (positions, UV corners,
// per-triangle shader slots); Subdivide() then turns it into Cycles subdivision faces using
// the source-polygon map, as Blender's geometry sync does for a subdivided mesh. Tessellation,
// OpenSubdiv Catmull-Clark, dicing and displacement are the pinned Cycles implementation.
//
// Cycles re-dices only from freshly synced subdivision data (Mesh::tessellate counts the base
// vertices from the current vertex array), so every change that affects a subdivided mesh
// rebuilds it from the accepted model, exactly like the G3 true-displacement re-upload.
static bool DicingSettingsChanged(const d::Model *previous, const d::Model& model)
{
	if (!previous) return true;
	const auto *a = previous->Get(d::Settings, 1, render::kSettingsField), *b = model.Get(d::Settings, 1, render::kSettingsField);
	if (a == b) return false;
	render::Settings x, y;
	if (a) render::Decode(a->data(), unsigned(a->size()), x);
	if (b) render::Decode(b->data(), unsigned(b->size()), y);
	return x.values[render::DicingRate] != y.values[render::DicingRate] ||
		x.values[render::OffscreenDicing] != y.values[render::OffscreenDicing] ||
		x.values[render::MaxSubdivisions] != y.values[render::MaxSubdivisions];
}
static bool SubdivisionInputsChanged(const d::Model *previous, const d::Model& model, d::U64 id, bool clayChanged)
{
	for (unsigned field : { 1u, d::kUvField, d::kAttributeField, d::binding::kMapField, d::binding::kMetaField, d::subdivision::kField, cinecycles::motion::kMeshField })
		if (Changed(previous, model, d::Mesh, id, field)) return true;
	return clayChanged || DicingSettingsChanged(previous, model);
}
void Subdivide(ccl::Scene& scene, ObjectHandle& h, const d::Model& model, d::U64 id, const unsigned char *subd)
{
	namespace s = d::subdivision;
	ccl::Mesh& mesh = *h.mesh;
	const unsigned faces = unsigned(mesh.num_triangles()), points = unsigned(mesh.num_verts());
	if (d::R32(subd + 4) != faces) throw std::runtime_error("Subdivision map does not match the mesh triangles");
	// Copy the triangle mesh before it is rebuilt as subdivision faces.
	const auto *position = mesh.get_position();
	std::vector<ccl::float3> base(points);
	for (unsigned i = 0; i < points; ++i) base[i] = position[i];
	std::vector<int> triangles(size_t(faces) * 3), shader(faces);
	std::vector<bool> smooth(faces);
	for (unsigned t = 0; t < faces; ++t)
	{
		for (unsigned j = 0; j < 3; ++j) triangles[t * 3 + j] = mesh.get_triangles()[t * 3 + j];
		shader[t] = mesh.get_shader()[t];
		smooth[t] = mesh.get_smooth()[t];
	}
	struct UvCopy { ccl::ustring name; bool standard; std::vector<ccl::float2> corners; };
	std::vector<UvCopy> uvs;
	const auto copyUv = [&](const ccl::Attribute *attr, ccl::ustring name, bool standard) {
		if (!attr || attr->type != ccl::TypeFloat2 || attr->element != ccl::ATTR_ELEMENT_CORNER) return;
		const auto *data = attr->data<ccl::float2>();
		uvs.push_back({ name, standard, std::vector<ccl::float2>(data, data + size_t(faces) * 3) });
	};
	for (const auto& name : h.uvAttributes) copyUv(mesh.attributes.find(name), name, false);
	copyUv(mesh.attributes.find(ccl::ATTR_STD_UV), ccl::ustring(), true);
	// Vertex Color / Vertex Map corner attributes follow the same face-corner rebuild.
	struct VertexCopy { ccl::ustring name; bool color; std::vector<ccl::float4> corners; };
	std::vector<VertexCopy> vertexCopies;
	for (const auto& name : h.vertexAttributes)
	{
		const auto *attr = mesh.attributes.find(name);
		if (!attr || attr->element != ccl::ATTR_ELEMENT_CORNER) continue;
		VertexCopy copy{ name, attr->type == ccl::TypeRGBA, std::vector<ccl::float4>(size_t(faces) * 3) };
		for (size_t c = 0; c < copy.corners.size(); ++c)
			copy.corners[c] = copy.color ? attr->data<ccl::float4>()[c] : ccl::make_float4(attr->data<float>()[c], 0, 0, 0);
		vertexCopies.push_back(std::move(copy));
	}
	// Rebuild polygons: the plugin emits a quad a,b,c,d as triangles (a,b,c),(a,c,d) with
	// polygon corners (0,1,2),(0,2,3), mirrored as (a,c,b),(a,d,c) with (0,2,1),(0,3,2); the
	// face keeps the emitted winding. A lone triangle (C4D triangle or a quad whose other half
	// was degenerate and skipped) stays a 3-corner face.
	std::vector<int> faceCount, cornerVertex;
	std::vector<unsigned> faceTriangle, cornerSource; // corner source = triangle * 3 + j
	for (unsigned t = 0; t < faces;)
	{
		const unsigned char *r = subd + s::kHeader + t * s::kRecord;
		bool quad = false;
		if (t + 1 < faces)
		{
			const unsigned char *q = r + s::kRecord;
			const unsigned mask = (1u << r[4]) | (1u << r[5]) | (1u << r[6]) | (1u << q[4]) | (1u << q[5]) | (1u << q[6]);
			quad = d::R32(q) == d::R32(r) && r[4] == 0 && q[4] == 0 && mask == 15u && triangles[t * 3] == triangles[(t + 1) * 3];
		}
		faceTriangle.push_back(t);
		if (quad)
		{
			unsigned source[4]{};
			for (unsigned k = 0; k < 2; ++k)
				for (unsigned j = 0; j < 3; ++j) source[subd[s::kHeader + (t + k) * s::kRecord + 4 + j]] = (t + k) * 3 + j;
			static constexpr unsigned order[2][4] = { { 0, 1, 2, 3 }, { 0, 3, 2, 1 } };
			const unsigned mirrored = r[5] > r[6] ? 1u : 0u;
			for (unsigned k = 0; k < 4; ++k)
			{
				const unsigned corner = source[order[mirrored][k]];
				cornerVertex.push_back(triangles[corner]);
				cornerSource.push_back(corner);
			}
			faceCount.push_back(4);
			t += 2;
		}
		else
		{
			for (unsigned j = 0; j < 3; ++j) { cornerVertex.push_back(triangles[t * 3 + j]); cornerSource.push_back(t * 3 + j); }
			faceCount.push_back(3);
			++t;
		}
	}
	const unsigned subdFaces = unsigned(faceCount.size()), corners = unsigned(cornerVertex.size());
	static constexpr ccl::Mesh::SubdivisionFVarInterpolation kUvSmooth[] = {
		ccl::Mesh::SUBDIVISION_FVAR_LINEAR_ALL, ccl::Mesh::SUBDIVISION_FVAR_LINEAR_CORNERS_ONLY,
		ccl::Mesh::SUBDIVISION_FVAR_LINEAR_CORNERS_PLUS1, ccl::Mesh::SUBDIVISION_FVAR_LINEAR_CORNERS_PLUS2,
		ccl::Mesh::SUBDIVISION_FVAR_LINEAR_BOUNDARIES, ccl::Mesh::SUBDIVISION_FVAR_LINEAR_NONE };
	render::Settings settings;
	if (const auto *b = model.Get(d::Settings, 1, render::kSettingsField)) render::Decode(b->data(), unsigned(b->size()), settings);
	const bool objectSpace = d::R32(subd + 12) == 1;
	mesh.clear(true); // keeps used shaders; resets attributes and subdivision_type
	mesh.set_subdivision_type(d::R32(subd + 8) == s::CatmullClark ? ccl::Mesh::SUBDIVISION_CATMULL_CLARK : ccl::Mesh::SUBDIVISION_LINEAR);
	mesh.set_subdivision_boundary_interpolation(d::R32(subd + 16) ? ccl::Mesh::SUBDIVISION_BOUNDARY_EDGE_ONLY : ccl::Mesh::SUBDIVISION_BOUNDARY_EDGE_AND_CORNER);
	mesh.set_subdivision_fvar_interpolation(kUvSmooth[d::R32(subd + 20)]);
	mesh.set_subd_adaptive_space(objectSpace ? ccl::Mesh::SUBDIVISION_ADAPTIVE_SPACE_OBJECT : ccl::Mesh::SUBDIVISION_ADAPTIVE_SPACE_PIXEL);
	mesh.set_subd_dicing_rate(objectSpace ? d::RF(subd + 28) : std::max(0.1f, d::RF(subd + 24) * settings.f(render::DicingRate)));
	mesh.set_subd_max_level(settings.i(render::MaxSubdivisions));
	mesh.set_subd_objecttoworld(Tfm(Data(model, d::Object, id, 1)));
	// Base vertex count is the vertex array before dicing; positions live in subd_attributes.
	mesh.resize_mesh(int(points), 0);
	auto *written = mesh.get_position_for_write();
	for (unsigned i = 0; i < points; ++i) written[i] = base[i];
	mesh.resize_subd_faces(int(subdFaces), int(corners));
	auto *subdPosition = mesh.subd_attributes.add(ccl::ATTR_STD_POSITION);
	subdPosition->resize(points);
	auto *basePosition = subdPosition->data_for_write<ccl::packed_float3>();
	for (unsigned i = 0; i < points; ++i) basePosition[i] = base[i];
	int *startCorner = mesh.get_subd_start_corner().data(), *numCorners = mesh.get_subd_num_corners().data();
	int *ptexOffset = mesh.get_subd_ptex_offset().data(), *faceCorners = mesh.get_subd_face_corners().data();
	int cursor = 0, ptex = 0;
	for (unsigned f = 0; f < subdFaces; ++f)
	{
		startCorner[f] = cursor;
		numCorners[f] = faceCount[f];
		ptexOffset[f] = ptex;
		ptex += faceCount[f] == 4 ? 1 : faceCount[f];
		cursor += faceCount[f];
		mesh.get_subd_shader()[f] = shader[faceTriangle[f]];
		mesh.get_subd_smooth()[f] = smooth[faceTriangle[f]];
	}
	for (unsigned c = 0; c < corners; ++c) faceCorners[c] = cornerVertex[c];
	mesh.tag_subd_face_corners_modified();
	mesh.tag_subd_start_corner_modified();
	mesh.tag_subd_num_corners_modified();
	mesh.tag_subd_shader_modified();
	mesh.tag_subd_smooth_modified();
	mesh.tag_subd_ptex_offset_modified();
	// UV maps become face-corner subdivision attributes; Cycles interpolates them while dicing
	// (UV Smooth = fvar interpolation) and recreates the mesh attributes of the same names.
	for (const auto& uv : uvs)
	{
		auto *attr = uv.standard ? mesh.subd_attributes.add(ccl::ATTR_STD_UV)
														 : mesh.subd_attributes.add(uv.name, ccl::TypeFloat2, ccl::ATTR_ELEMENT_CORNER);
		auto *data = attr->data_for_write<ccl::float2>();
		for (unsigned c = 0; c < corners; ++c) data[c] = uv.corners[cornerSource[c]];
	}
	for (const auto& copy : vertexCopies)
	{
		auto *attr = mesh.subd_attributes.add(copy.name, copy.color ? ccl::TypeRGBA : ccl::TypeFloat, ccl::ATTR_ELEMENT_CORNER);
		if (copy.color) { auto *data = attr->data_for_write<ccl::float4>(); for (unsigned c = 0; c < corners; ++c) data[c] = copy.corners[cornerSource[c]]; }
		else { auto *data = attr->data_for_write<float>(); for (unsigned c = 0; c < corners; ++c) data[c] = copy.corners[cornerSource[c]].x; }
	}
	mesh.tag_update(&scene, true);
	h.subdivided = true;
	++subdivisionBuilds;
}
