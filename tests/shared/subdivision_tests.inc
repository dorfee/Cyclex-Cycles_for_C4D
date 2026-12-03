// SPDX-License-Identifier: GPL-3.0-or-later
// Prepared source cases (G3b Mesh field 7); no test execution without the user's command.
static d::Bytes SubdivisionFixture(unsigned triangles, unsigned type = d::subdivision::CatmullClark)
{
 namespace s=d::subdivision;
 d::Bytes b(s::kHeader+(type?triangles*s::kRecord:0));
 d::W32(b.data(),s::kVersion);
 if(!type)return b; // Off tombstone
 d::W32(b.data()+4,triangles);d::W32(b.data()+8,type);d::W32(b.data()+16,1);d::W32(b.data()+20,4);
 d::WF(b.data()+24,1.0f);d::WF(b.data()+28,0.01f);
 for(unsigned t=0;t<triangles;++t) { // quads: (0,1,2),(0,2,3)
  auto* r=b.data()+s::kHeader+t*s::kRecord;d::W32(r,t/2);
  r[4]=0;r[5]=t%2?2:1;r[6]=t%2?3:2;
 }
 return b;
}
static void SubdivisionContract()
{
 namespace s=d::subdivision;
 auto quad=SubdivisionFixture(2);
 Require(s::Valid(quad.data(),unsigned(quad.size())) && s::Enabled(quad.data()),"Catmull-Clark quad map rejected");
 auto off=SubdivisionFixture(0,0);
 Require(s::Valid(off.data(),unsigned(off.size())) && !s::Enabled(off.data()),"Off tombstone rejected");
 auto offWithRecords=off;offWithRecords.resize(off.size()+s::kRecord);
 Require(!s::Valid(offWithRecords.data(),unsigned(offWithRecords.size())),"Off tombstone with records accepted");
 auto repeated=quad;repeated[s::kHeader+5]=0;
 Require(!s::Valid(repeated.data(),unsigned(repeated.size())),"repeated polygon corner accepted");
 auto corner=quad;corner[s::kHeader+6]=4;
 Require(!s::Valid(corner.data(),unsigned(corner.size())),"polygon corner 4 accepted");
 auto type=quad;d::W32(type.data()+8,3);
 Require(!s::Valid(type.data(),unsigned(type.size())),"unknown subdivision type accepted");
 auto uv=quad;d::W32(uv.data()+20,6);
 Require(!s::Valid(uv.data(),unsigned(uv.size())),"unknown UV smooth accepted");
 auto scale=quad;d::WF(scale.data()+24,0.0f);
 Require(!s::Valid(scale.data(),unsigned(scale.size())),"zero dicing scale accepted");
 auto truncated=quad;truncated.pop_back();
 Require(!s::Valid(truncated.data(),unsigned(truncated.size())),"truncated triangle map accepted");
}
