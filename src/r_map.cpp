#include <algorithm>
#include <cassert>
#include <cstdlib>
#include <cstring>
#include <ratio>
#include <string>
#include <string.h>
#include <unordered_map>
#include <vector>
#include "bsp.h"
#include "common/nums.h"
#include "lit.h"
#include "message.h"
#include "raylib.h"
#include "raymath.h"
#include "rlgl.h"
#include "r_map.h"
#include "geo.h"
#include "vis.h"
#include "rlgl.h"

static const Color alpha_key = (Color) { 159, 91, 83, 255 };
void ProcessImage(Image *img) {
	ImageColorReplace(img, alpha_key, BLANK);
}

//static const char* tex_dir = "./tools/Pr5/textures/custom/";
static const char* tex_dir = "/home/kai/.pr_tools/Pr5/textures/custom/";
std::unordered_map<std::string, Texture2D> tex_resource_map;

Shader lm_shader;
static r_Map *_r_map_self = NULL;
Lightmap *lm_GetInstance() { return &_r_map_self->lm; }

typedef struct {
	Mesh mesh;

	std::vector<int> faces;
	std::string mipname;

	int tri_array_len;
	int cursor;

} MeshInfo;

Model *r_BspLeafToModels(Bsp_Data *bsp, Lightmap *lm, i32 leaf_id, int *n_out, u8 *flags) {
	Model *models = NULL;

	Bsp_Leaf *leaf = &bsp->leaves[leaf_id];		

	std::vector<u32> _used_miptexs;
	std::unordered_map<u32, MeshInfo> _mesh_info_map;

	for(u16 i = 0; i < leaf->num_faces; i++) {
		u16 face_id = bsp->list_faces.faces[leaf->first_face + i];

		Bsp_Face *face = &bsp->faces[face_id];
		Bsp_Texinfo *texinfo = &bsp->texinfos[face->texinfo];
		Bsp_Miptex *mip = &bsp->miptexs[texinfo->miptex_id];

		if(_mesh_info_map.find(texinfo->miptex_id) == _mesh_info_map.end()) {
			_used_miptexs.push_back(texinfo->miptex_id);

			MeshInfo new_mesh_info;
			new_mesh_info.mesh = (Mesh) {0};
			
			new_mesh_info.tri_array_len = 0;
			new_mesh_info.cursor = 0;
			new_mesh_info.mipname = mip->name;

			_mesh_info_map[texinfo->miptex_id] = new_mesh_info;
		}

		MeshInfo *mesh_info = &_mesh_info_map[texinfo->miptex_id];
		mesh_info->tri_array_len += face->num_edges - 2;
	}

	for(u32 mip_id : _used_miptexs) {
		if(_mesh_info_map.find(mip_id) == _mesh_info_map.end())
			continue;

		MeshInfo *mesh_info = &_mesh_info_map[mip_id];
		if(mesh_info->tri_array_len <= 0)
			continue;

		Mesh *mesh = &mesh_info->mesh;

		mesh->triangleCount = mesh_info->tri_array_len;
		mesh->vertexCount 	= mesh_info->tri_array_len * 3;

		mesh->vertices 		= (float*)MemAlloc(sizeof(float) * mesh->vertexCount * 3); 
		mesh->normals 		= (float*)MemAlloc(sizeof(float) * mesh->vertexCount * 3);

		mesh->texcoords 	= (float*)MemAlloc(sizeof(float) * mesh->vertexCount * 2); 
		mesh->texcoords2 	= (float*)MemAlloc(sizeof(float) * mesh->vertexCount * 2);
	}

	for(u16 i = 0; i < leaf->num_faces; i++) {
		u16 face_id = bsp->list_faces.faces[leaf->first_face + i];
		Bsp_Face *face = &bsp->faces[face_id];

		Bsp_Texinfo *texinfo = &bsp->texinfos[face->texinfo];
		Bsp_Miptex *mip = &bsp->miptexs[texinfo->miptex_id];
		
		if(_mesh_info_map.find(texinfo->miptex_id) == _mesh_info_map.end())
			continue;

		MeshInfo *mesh_info = &_mesh_info_map[texinfo->miptex_id];
		if(mesh_info->tri_array_len <= 0)
			continue;

		Vector3 face_verts[face->num_edges];
		Mesh *mesh = &mesh_info->mesh;
		int *vert_id = &mesh_info->cursor;

		for(i32 j = 0; j < face->num_edges; j++) {
			i32 list_edge = bsp->list_edges.edges[face->first_edge + j];

			face_verts[j] = (list_edge >= 0)
				? bsp->vertices[bsp->edges[ list_edge].v[0]] 
				: bsp->vertices[bsp->edges[-list_edge].v[1]];
		}

		Vector3 normal = *(Vector3 *)bsp->planes[face->plane].normal;
		if(face->side) normal = Vector3Negate(normal);

		Lm_DecoupledEntry *lm_entry = &bsp->bspx_lm.entries[face_id];
		Rectangle *uv = &lm->uvs[face_id];
		
		// Copy face data to mesh
		for(i32 j = 1; j < face->num_edges - 1; j++) {
			// Build triangle with correct winding order
			Tri tri = (Tri) { .vertices = { face_verts[0], face_verts[j+1], face_verts[j] }, .normal = normal }; 

			for(i8 k = 0; k < 3; k++) {
				// Vertices
				memcpy(&mesh->vertices[*vert_id*3], &tri.vertices[k], sizeof(Vector3));
				// Normal
				memcpy(&mesh->normals[*vert_id*3], &tri.normal, sizeof(Vector3));
				// Texture coordinates				
				mesh->texcoords[*vert_id*2+0] = (Vector3DotProduct(tri.vertices[k], texinfo->vec_s) + texinfo->dist_s) / mip->width;
				mesh->texcoords[*vert_id*2+1] = (Vector3DotProduct(tri.vertices[k], texinfo->vec_t) + texinfo->dist_t) / mip->height;
				// Lightmap coordinates
				if(lm_entry->w == 0 || lm_entry->h == 0) {
					mesh->texcoords2[*vert_id*2+0] = 2.0f / lm->tex.width;
					mesh->texcoords2[*vert_id*2+1] = 2.0f / lm->tex.height;
				} else {
					float lm_u = Vector3DotProduct(tri.vertices[k], lm_entry->vec_s) + lm_entry->dist_s;
					float lm_v = Vector3DotProduct(tri.vertices[k], lm_entry->vec_t) + lm_entry->dist_t;
					mesh->texcoords2[*vert_id*2+0] = (uv->x + lm_u + 0.5f) / lm->tex.width; 
					mesh->texcoords2[*vert_id*2+1] = (uv->y + lm_v + 0.5f) / lm->tex.height;
				}
				// Increment vertex cursor
				(*vert_id)++;
			}
		}
	}

	*n_out = 0;
	models = (Model*)malloc(sizeof(Model) * _used_miptexs.size());

	for(u32 mip_id : _used_miptexs) {
		if(_mesh_info_map.find(mip_id) == _mesh_info_map.end())
			continue;

		MeshInfo *mesh_info = &_mesh_info_map[mip_id];
		if(mesh_info->tri_array_len <= 0)
			continue;

		if(mip_id >= bsp->num_miptexs)
			continue;

		Mesh *mesh = &mesh_info->mesh;
		UploadMesh(mesh, false);

		Model model = LoadModelFromMesh(*mesh);
		model.materials[0].maps[0].texture = tex_resource_map[mesh_info->mipname];
		model.materials[0].maps[1].texture = lm->tex;
		model.materials[0].shader = lm_shader;

		// Get mip prefix
		char pref[3]; 
		const char *mip_str = mesh_info->mipname.c_str();
		memcpy(pref, mip_str, 3);

		// Set conditional flags
		if(strncmp(pref, "sky", 3) == 0) flags[*n_out] |= RBRUSH_FLAG_SKIP;
		if(pref[0] == '{') flags[*n_out] |= RBRUSH_FLAG_TRANSLUCENT;
		if(pref[0] == '$') flags[*n_out] |= RBRUSH_FLAG_FULLBRIGHT;

		models[(*n_out)++] = model;
	}

	return models;
}

/*
Model *r_BspLeafToModels(Bsp_Data *bsp, Lightmap *lm, i32 leaf_id, int *n_out, u8 *flags) {
	Model *models = NULL;

	Bsp_Leaf *leaf = &bsp->leaves[leaf_id];

	std::vector<u32> used_texs;

	std::unordered_map<u32, Mesh> mesh_map;
	std::unordered_map<u32, int> cursor_map;
	std::unordered_map<u32, int> n_tris_map;
	std::unordered_map<u32, std::string> mipname_map;

	for(u16 i = 0; i < leaf->num_faces; i++) {
		u16 face_id = bsp->list_faces.faces[leaf->first_face + i];

		Bsp_Face *face = &bsp->faces[face_id];
		Bsp_Texinfo *texinfo = &bsp->texinfos[face->texinfo];
		Bsp_Miptex *mip = &bsp->miptexs[texinfo->miptex_id];

		if(!n_tris_map[texinfo->miptex_id])
			used_texs.push_back(texinfo->miptex_id);

		n_tris_map[texinfo->miptex_id] += face->num_edges - 2;
		mipname_map[texinfo->miptex_id] = mip->name;
	}

	// Allocate memory for mesh data (vertices, normals, texture coordinates etc.) 
	for(u32 tex_id : used_texs) {
		if(!n_tris_map[tex_id]) continue;
		cursor_map[tex_id] = 0;

		Mesh *mesh = &mesh_map[tex_id]; 
		
		mesh->triangleCount = n_tris_map[tex_id];
		mesh->vertexCount 	= n_tris_map[tex_id] * 3;

		mesh->vertices 		= (float*)MemAlloc(sizeof(float) * mesh->vertexCount * 3); 
		mesh->normals 		= (float*)MemAlloc(sizeof(float) * mesh->vertexCount * 3);

		mesh->texcoords 	= (float*)MemAlloc(sizeof(float) * mesh->vertexCount * 2); 
		mesh->texcoords2 	= (float*)MemAlloc(sizeof(float) * mesh->vertexCount * 2);
	}

	// Write data
	for(u16 i = 0; i < leaf->num_faces; i++) {
		u16 face_id = bsp->list_faces.faces[leaf->first_face + i];
		Bsp_Face *face = &bsp->faces[face_id];

		Bsp_Texinfo *texinfo = &bsp->texinfos[face->texinfo];
		Bsp_Miptex *mip = &bsp->miptexs[texinfo->miptex_id];

		if(n_tris_map[texinfo->miptex_id] <= 0)
			continue;

		Vector3 face_verts[face->num_edges];
		Mesh *mesh = &mesh_map[texinfo->miptex_id];
		int *vert_id = &cursor_map[texinfo->miptex_id];

		for(i32 j = 0; j < face->num_edges; j++) {
			i32 list_edge = bsp->list_edges.edges[face->first_edge + j];

			face_verts[j] = (list_edge >= 0
				? bsp->vertices[bsp->edges[list_edge].v[0]] 
				: bsp->vertices[bsp->edges[-list_edge].v[1]] 
			);
		}

		Vector3 normal = *(Vector3 *)bsp->planes[face->plane].normal;
		if(face->side) normal = Vector3Negate(normal);

		Lm_DecoupledEntry *lm_entry = &bsp->bspx_lm.entries[face_id];
		Rectangle *uv = &lm->uvs[face_id];

		// Copy face data to mesh
		for(i32 j = 1; j < face->num_edges - 1; j++) {
			// Build triangle with correct winding order
			Tri tri = (Tri) { .vertices = { face_verts[0], face_verts[j+1], face_verts[j] }, .normal = normal }; 

			for(i8 k = 0; k < 3; k++) {
				// Vertices
				memcpy(&mesh->vertices[*vert_id*3], &tri.vertices[k], sizeof(Vector3));
				// Normal
				memcpy(&mesh->normals[*vert_id*3], &tri.normal, sizeof(Vector3));
				// Texture coordinates				
				mesh->texcoords[*vert_id*2+0] = (Vector3DotProduct(tri.vertices[k], texinfo->vec_s) + texinfo->dist_s) / mip->width;
				mesh->texcoords[*vert_id*2+1] = (Vector3DotProduct(tri.vertices[k], texinfo->vec_t) + texinfo->dist_t) / mip->height;
				// Lightmap coordinates
				if(lm_entry->w == 0 || lm_entry->h == 0) {
					mesh->texcoords2[*vert_id*2+0] = 2.0f / lm->tex.width;
					mesh->texcoords2[*vert_id*2+1] = 2.0f / lm->tex.height;
				} else {
					float lm_u = Vector3DotProduct(tri.vertices[k], lm_entry->vec_s) + lm_entry->dist_s;
					float lm_v = Vector3DotProduct(tri.vertices[k], lm_entry->vec_t) + lm_entry->dist_t;
					mesh->texcoords2[*vert_id*2+0] = (uv->x + lm_u + 0.5f) / lm->tex.width; 
					mesh->texcoords2[*vert_id*2+1] = (uv->y + lm_v + 0.5f) / lm->tex.height;
				}
				// Increment vertex cursor
				(*vert_id)++;
			}
		}
	}

	models = (Model*)malloc(sizeof(Model) * used_texs.size());
	*n_out = 0;

	for(u32 tex_id : used_texs) {
		if(n_tris_map[tex_id] <= 0)		continue;
		if(tex_id >= bsp->num_miptexs) 	continue;

		Mesh *mesh = &mesh_map[tex_id];
		UploadMesh(mesh, false);

		Model model = LoadModelFromMesh(*mesh);
		model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture = tex_resource_map[mipname_map[tex_id]];
		model.materials[0].maps[1].texture = lm->tex;
		model.materials[0].shader = lm_shader;
		//GenTextureMipmaps(&model.materials[0].maps[MATERIAL_MAP_DIFFUSE].texture);
		//GenTextureMipmaps(&model.materials[0].maps[1].texture);

		// Get mip prefix
		char pref[3]; 
		const char *mip_str = mipname_map[tex_id].c_str();
		memcpy(pref, mip_str, 3);

		// Set conditional flags
		if(strncmp(pref, "sky", 3) == 0) flags[*n_out] |= RBRUSH_FLAG_SKIP;
		if(pref[0] == '{') flags[*n_out] |= RBRUSH_FLAG_TRANSLUCENT;
		if(pref[0] == '$') flags[*n_out] |= RBRUSH_FLAG_FULLBRIGHT;

		models[(*n_out)++] = model;
	}

	return models;
}
*/

r_Brush *r_BspLeafToRenderBrushes(Bsp_Data *bsp, Lightmap *lm, i32 leaf_id, i32 *n_out) {
	r_Brush *rbrushes = NULL;
	*n_out = 0;

	int model_count = 0;
	u8 *flags = (u8*)calloc(128, sizeof(u8));
	Model *models = r_BspLeafToModels(bsp, lm, leaf_id, &model_count, flags);
	
	rbrushes = (r_Brush*)malloc(sizeof(r_Brush) * model_count);
	for(int i = 0; i < model_count; i++) {
		r_Brush rb = (r_Brush) {0};
		rb.model = models[i];
		rb.aabb = GetModelBoundingBox(rb.model);
		rb.flags = flags[i];
		rb.leaf = leaf_id;

		rbrushes[(*n_out)++] = rb;
	}

	return rbrushes;
}

#define RMAP_START_CAP 2048
void r_Map::Build(Bsp_Data *bsp) {
	if(!_r_map_self) _r_map_self = this;

	Unload();

	if(!IsShaderValid(lm_shader)) {
		lm_shader = LoadShader("./resources/shaders/lit_v.glsl", "./resources/shaders/lit_f.glsl");
	}

	const i32 mode = 0;
	const f32 overbright = 4.0f;
	SetShaderValue(lm_shader, GetShaderLocation(lm_shader, "overbright"), &overbright, SHADER_UNIFORM_FLOAT);
	SetShaderValue(lm_shader, GetShaderLocation(lm_shader, "draw_mode"), &mode, SHADER_UNIFORM_INT);
	lm = lm_Construct(bsp);

	for(u32 i = 0; i < bsp->num_miptexs; i++) {
		Bsp_Miptex *mip = &bsp->miptexs[i];
		if(tex_resource_map.find(mip->name) != tex_resource_map.end())
			continue;

		Image img = LoadImage(TextFormat("%s%s.png", tex_dir, mip->name));
		ProcessImage(&img);
		tex_resource_map[mip->name] = LoadTextureFromImage(img);
		UnloadImage(img);
		GenTextureMipmaps(&tex_resource_map[mip->name]);
		SetTextureFilter(tex_resource_map[mip->name], TEXTURE_FILTER_ANISOTROPIC_8X);
	}

	rbrush_cap = RMAP_START_CAP; 
	rbrushes = (r_Brush*)malloc(sizeof(r_Brush) * rbrush_cap);

	// Make world render brushes
	for(i32 i = 0; i < bsp->models[0].num_leaves; i++) {
		i32 n = 0;
		r_Brush *temp = (r_Brush*)r_BspLeafToRenderBrushes(bsp, &lm, i, &n);
		for(int j = 0; j < n; j++) Push_rBrush(temp[j]);
	}

	rbrushes = (r_Brush*)realloc(rbrushes, sizeof(r_Brush) * rbrush_count);
	vis_list = (bool*)calloc(bsp->num_leaves, sizeof(bool));

	// Sort render brushes by texture
	// *NOTE:
	// This is a tiny optimization.  
	// I wasn't sure if it'd work since the draw step has to go through vis but, 
	// measuring the amount of texture swaps per frame before and after shows that it's reduced after sorting.
	for(u32 i = 0; i < rbrush_count; i++) {
		for(u32 j = i + 1; j < rbrush_count; j++) {
			if(rbrushes[i].model.materials[0].maps[0].texture.id < rbrushes[j].model.materials[0].maps[0].texture.id)
				continue;

			r_Brush temp_brush = rbrushes[i];
			rbrushes[i] = rbrushes[j];
			rbrushes[j] = temp_brush;
		}
	}
}

void r_Map::Unload() {
	if(IsShaderValid(lm_shader)) UnloadShader(lm_shader);
	lm_shader = (Shader) {0};

	for(auto &[str, tex] : tex_resource_map) if(IsTextureValid(tex)) UnloadTexture(tex);
	tex_resource_map.clear();

	for(u32 i = 0; i < rbrush_count; i++) {
		UnloadModel(rbrushes[i].model); 
		rbrushes[i] = (r_Brush) {0};
	}

	rbrush_count = 0;
	rbrush_cap = 0;
	if(rbrushes) free(rbrushes);
	if(vis_list) free(vis_list);
}

void r_Map::Tick(Bsp_Data *bsp, Camera3D camera) {
	lm_Update(&lm, bsp, GetTime());
}

void r_Map::Draw(Bsp_Data *bsp, Camera3D camera) {
	UpdateVis(bsp, camera.position);
	//lm_Update(&lm, bsp, GetTime());
	
	std::vector<u32> alpha_brushes;

	//int num_swaps = 0;
	
	for(u32 i = 0; i < rbrush_count; i++) {
		r_Brush *rbrush = &rbrushes[i];
		// Skip non-visible leaves
		if(!vis_list[rbrush->leaf]) continue;
		// Skip brushes with designated flag 
		if(rbrush->flags & RBRUSH_FLAG_SKIP) continue;
		// Skip translucent brushes,
		// save their id to draw later in alpha step
		if(rbrush->flags & RBRUSH_FLAG_TRANSLUCENT) {
			alpha_brushes.push_back(i);
			continue;
		}
		// Render rbrush models
		DrawModel(rbrush->model, Vector3Zero(), 1.0f, WHITE);

		/*
		if(i && rbrush->model.materials[0].maps[0].texture.id != rbrushes[i-1].model.materials->maps[0].texture.id) {
			++num_swaps;
		}
		*/
	}

	//rlDrawRenderBatchActive();

	Vector3 cam_dir = Vector3Normalize(Vector3Subtract(camera.target, camera.position));

	u32 alpha_brushes_sorted[alpha_brushes.size()];
	float denoms[alpha_brushes.size()];

	for(int i = 0; i < (int)alpha_brushes.size(); i++) {
		r_Brush *rbrush = &rbrushes[alpha_brushes[i]];
		alpha_brushes_sorted[i] = alpha_brushes[i];
		
		BoundingBox box = GetModelBoundingBox(rbrush->model);
		Vector3 n = Vector3Clamp(camera.position, box.min, box.max);

		denoms[i] = Vector3DotProduct(cam_dir, Vector3Subtract(n, camera.position));
	}

	for(int i = 0; i < (int)alpha_brushes.size(); i++) {
		for(int j = i + 1; j < (int)alpha_brushes.size(); j++) {
			if(denoms[j] < denoms[i])
				continue;

			float temp_denom = denoms[j];
			denoms[j] = denoms[i];
			denoms[i] = temp_denom;

			u32 temp_index = alpha_brushes_sorted[j];
			alpha_brushes_sorted[j] = alpha_brushes_sorted[i];
			alpha_brushes_sorted[i] = temp_index;
		}
	}

	//rlDisableDepthMask();
	//rlDisableBackfaceCulling();
	for(int i = 0; i < (int)alpha_brushes.size(); i++) {
		u32 id = alpha_brushes_sorted[i];	
		r_Brush *rbrush = &rbrushes[id];
		DrawModel(rbrush->model, Vector3Zero(), 1.0f, WHITE);
		/*
		if(i && rbrush->model.materials[0].maps[0].texture.id != rbrushes[i-1].model.materials->maps[0].texture.id) {
			++num_swaps;
		}
		*/
	}
	//rlEnableBackfaceCulling();
	//rlEnableDepthMask();

	//printf("%d\n", num_swaps);
}

void r_Map::UpdateVis(Bsp_Data *bsp, Vector3 camera_position) {
	// Get current occupied leaf index at camera position
	i32 curr_leaf = vis_FindLeaf(bsp, camera_position);	

	Bsp_Leaf *leaf = &bsp->leaves[curr_leaf];	
	if(leaf->vis_ofs < 0) {
		// No vis data for leaf, render everything
		memset(vis_list, 1, bsp->num_leaves);
		return;
	}

	u8 *vis = bsp->vis + leaf->vis_ofs;
	u32 leafnum = 1;

	while(leafnum < bsp->num_leaves) {
		if(*vis == 0) {
			vis++;
			u32 run = (u32)(*vis) * 8;
			vis++;
			u32 count = (run < bsp->num_leaves - leafnum) ? run : (bsp->num_leaves - leafnum);
			memset(&vis_list[leafnum], 0, count);
			leafnum += run;
		} else {
			u8 byte = *vis++;
			for(i32 bit = 0; bit < 8 && leafnum < bsp->num_leaves; bit++, leafnum++) {
				vis_list[leafnum] = (byte >> bit) & 1;
			}
		}
	}

	vis_list[curr_leaf] = 1;
}


// This function is used to convert a full bsp model to Raylib model.
// It's very similar to r_BspLeafToRenderBrushes().   
// Useful for brush entities that will move around the world.
Model r_BspModelToRenderModel(Bsp_Data *bsp, Lightmap *lm, i32 model_idx) {
	Model _rmodel = (Model) {0}; 
	_rmodel.transform = MatrixIdentity();

	Bsp_Model *bsp_model = &bsp->models[model_idx];

	std::vector<u32> _used_miptexs;
	std::unordered_map<u32, MeshInfo> _mesh_info_map;
	
	for(int i = 0; i < bsp_model->num_faces; i++) {
		int face_id = bsp_model->first_face + i;
		Bsp_Face *face = &bsp->faces[face_id];

		Bsp_Texinfo *texinfo = &bsp->texinfos[face->texinfo];
		Bsp_Miptex *mip = &bsp->miptexs[texinfo->miptex_id];	

		if(_mesh_info_map.find(texinfo->miptex_id) == _mesh_info_map.end()) {
			_used_miptexs.push_back(texinfo->miptex_id);

			MeshInfo new_mesh_info;
			new_mesh_info.mesh = (Mesh) {0};
			
			new_mesh_info.tri_array_len = 0, new_mesh_info.cursor = 0;
			_mesh_info_map[texinfo->miptex_id] = new_mesh_info;
		}

		MeshInfo *mesh_info = &_mesh_info_map[texinfo->miptex_id];

		mesh_info->tri_array_len += face->num_edges - 2;
		mesh_info->mipname = mip->name;

		mesh_info->faces.push_back(face_id);
	}

	// Allocate memory for model's mesh array:
	// * There is one material/texture per mesh so use the size of the used textures vector.
	_rmodel.meshes = (Mesh*)MemAlloc(sizeof(Mesh) * _used_miptexs.size()); 
	// For materials:
	_rmodel.materials = (Material*)MemAlloc(sizeof(Material) * _used_miptexs.size());
	// For meshMaterial: 
	_rmodel.meshMaterial = (int*)MemAlloc(sizeof(int) * _used_miptexs.size());
	// *NOTE: 
	// Might have to change this later! 
	// (actually it's fine yay) 
	for(int i = 0; i < (int)_used_miptexs.size(); i++) _rmodel.meshMaterial[i] = i;

	for(u32 mip_id : _used_miptexs) {
		if(_mesh_info_map.find(mip_id) == _mesh_info_map.end()) 	
			continue;

		MeshInfo *mesh_info = &_mesh_info_map[mip_id]; 
		// Skip if no tris
		Mesh *mesh = &mesh_info->mesh;
		
		// Allocate
		mesh->triangleCount = mesh_info->tri_array_len;
		mesh->vertexCount 	= mesh_info->tri_array_len * 3;

		mesh->vertices 		= (float*)MemAlloc(sizeof(float) * mesh->vertexCount * 3); 
		mesh->normals 		= (float*)MemAlloc(sizeof(float) * mesh->vertexCount * 3);

		mesh->texcoords 	= (float*)MemAlloc(sizeof(float) * mesh->vertexCount * 2); 
		mesh->texcoords2 	= (float*)MemAlloc(sizeof(float) * mesh->vertexCount * 2);

		// Initialize
		for(int face_id : mesh_info->faces) {
			Bsp_Face *face = &bsp->faces[face_id];	
			Bsp_Texinfo *texinfo = &bsp->texinfos[face->texinfo];
			Bsp_Miptex *mip = &bsp->miptexs[texinfo->miptex_id];

			int *vert_id = &mesh_info->cursor;
			Vector3 face_verts[face->num_edges];

			for(int j = 0; j < face->num_edges; j++) {
				int list_edge = bsp->list_edges.edges[face->first_edge + j];
				face_verts[j] = ( list_edge >= 0 ? bsp->vertices[bsp->edges[list_edge].v[0]]  : bsp->vertices[bsp->edges[-list_edge].v[1]]  );
			}

			Vector3 normal = *(Vector3 *)bsp->planes[face->plane].normal;
			if(face->side) normal = Vector3Negate(normal);

			Lm_DecoupledEntry *lm_entry = &bsp->bspx_lm.entries[face_id];
			Rectangle *uv = &lm->uvs[face_id];
			
			// Copy face data to mesh
			for(int j = 1; j < face->num_edges - 1; j++) {
				// Build triangle with correct winding order
				Tri tri = (Tri) { .vertices = { face_verts[0], face_verts[j+1], face_verts[j] }, .normal = normal }; 

				for(i8 k = 0; k < 3; k++) {
					// Vertices
					memcpy(&mesh->vertices[*vert_id*3], &tri.vertices[k], sizeof(Vector3));
					// Normal
					memcpy(&mesh->normals[*vert_id*3], &tri.normal, sizeof(Vector3));
					// Texture coordinates				
					mesh->texcoords[*vert_id*2+0] = (Vector3DotProduct(tri.vertices[k], texinfo->vec_s) + texinfo->dist_s) / mip->width;
					mesh->texcoords[*vert_id*2+1] = (Vector3DotProduct(tri.vertices[k], texinfo->vec_t) + texinfo->dist_t) / mip->height;
					// Lightmap coordinates
					if(lm_entry->w == 0 || lm_entry->h == 0) {
						mesh->texcoords2[*vert_id*2+0] = 2.0f / lm->tex.width;
						mesh->texcoords2[*vert_id*2+1] = 2.0f / lm->tex.height;
					} else {
						float lm_u = Vector3DotProduct(tri.vertices[k], lm_entry->vec_s) + lm_entry->dist_s;
						float lm_v = Vector3DotProduct(tri.vertices[k], lm_entry->vec_t) + lm_entry->dist_t;
						mesh->texcoords2[*vert_id*2+0] = (uv->x + lm_u + 0.5f) / lm->tex.width; 
						mesh->texcoords2[*vert_id*2+1] = (uv->y + lm_v + 0.5f) / lm->tex.height;
					}
					(*vert_id)++;
				}
			}
		}
		
		Material *_material = &_rmodel.materials[_rmodel.materialCount++];
		*_material = LoadMaterialDefault();
		_material->maps[0].texture = tex_resource_map[mesh_info->mipname];							// Diffuse
		_material->maps[1].texture = lm->tex;														// Lightmap
		_material->shader = lm_shader;																// Shader *
		
		msg_Print(mesh_info->mipname, ANSI_MAGENTA);
		
		// Last step, Load mesh to gpu and assign to model
		UploadMesh(mesh, false);
		_rmodel.meshes[_rmodel.meshCount++] = *mesh;
	}

	return _rmodel;
}


