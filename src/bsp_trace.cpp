#include <string.h>
#include "geo.h"
#include "message.h"
#include "raylib.h"
#include "raymath.h"
#include "bsp_trace.h"
#include "ent.h"

int bsp_PointContents(Bsp_Hull *hull, int num, Vector3 point) {
	float d;
	Bsp_ClipNode *node;
	Bsp_Plane *plane;

	while(num >= 0) {
		// Bad node number, shouldn't happen
		if(num < hull->first_clipnode || num > hull->last_clipnode)
			return 0;

		node = &hull->clipnodes[num];
		plane = &hull->planes[node->plane];
		d = PlaneDistance(point, *(Plane*)plane);

		if(d < 0)
			num = node->children[1];
		else 
			num = node->children[0];
	}

	return num;
}

#define	DIST_EPSILON	(0.03125)
Bsp_TraceData Bsp_TraceDataEmpty() {
	Bsp_TraceData data = {0};
	data.all_solid = true;
	data.fraction = 1;
	return data;
}

bool bsp_RecursiveTraceEx(Bsp_Hull *hull, i32 node_num, float p1_frac, float p2_frac, Vector3 p1, Vector3 p2, Bsp_TraceData *trace) {
	Bsp_ClipNode *node;
	Bsp_Plane *plane;
	float t1, t2;
	Vector3 mid;
	int side;
	float mid_frac;
	float frac;

	// Check for empty
	if(node_num < 0) {
		if(node_num != CONTENTS_SOLID) {
			trace->all_solid = false;

			if(node_num == CONTENTS_EMPTY)
				trace->in_open = true;
			else 	
				trace->in_water = true;
		} else 
			trace->start_solid = true;

		return true;	// Empty
	}

	if(node_num < hull->first_clipnode || node_num > hull->last_clipnode) {
		// Bad node number	
		return true;
	}

	node = &hull->clipnodes[node_num];
	plane = &hull->planes[node->plane];

	Vector3 norm = *(Vector3 *) plane->normal;
	if(plane->type < 3) {
		float3 p1_f3 = Vector3ToFloatV(p1);
		float3 p2_f3 = Vector3ToFloatV(p2);

		t1 =  p1_f3.v[plane->type] - plane->dist;
		t2 =  p2_f3.v[plane->type] - plane->dist;

		p1 = *(Vector3 *) p1_f3.v;
		p2 = *(Vector3 *) p2_f3.v;

	} else {

		t1 = Vector3DotProduct(norm, p1) - plane->dist;
		t2 = Vector3DotProduct(norm, p2) - plane->dist;
	}

	if(t1 >= 0 && t2 >= 0)
		return bsp_RecursiveTraceEx(hull, node->children[0], p1_frac, p2_frac, p1, p2, trace);

	if(t1 < 0 && t2 < 0)
		return bsp_RecursiveTraceEx(hull, node->children[1], p1_frac, p2_frac, p1, p2, trace);

	if(t1 < 0)
		frac = (t1 + DIST_EPSILON) / (t1 - t2);
	else 
		frac = (t1 - DIST_EPSILON) / (t1 - t2);

	frac = Clamp(frac, 0, 1);

	mid_frac = p1_frac + (p2_frac - p1_frac) * frac; 

	float3 m = {0};
	float3 p1_f3 = Vector3ToFloatV(p1);
	float3 p2_f3 = Vector3ToFloatV(p2);
	for(short i = 0; i < 3; i++) 
		m.v[i] = p1_f3.v[i] + frac*(p2_f3.v[i] - p1_f3.v[i]);

	mid = *(Vector3 *) m.v;
	side = (t1 < 0);

	// Move up to node
	if(!bsp_RecursiveTraceEx(hull, node->children[side], p1_frac, mid_frac, p1, mid, trace))
		return false;

	// Go past node
	if(bsp_PointContents(hull, node->children[side^1], mid) != CONTENTS_SOLID)
		return bsp_RecursiveTraceEx(hull, node->children[side^1], mid_frac, p2_frac, mid, p2, trace);

	// Never go out of solid area
	if(trace->all_solid)
		return false;

	if(!side) {
		memcpy(trace->plane.normal, plane->normal, sizeof(float) * 3);
		trace->plane.dist = plane->dist;

	} else {
		for(short i = 0; i < 3; i++)
			trace->plane.normal[i] = -plane->normal[i];
		
		trace->plane.dist = -plane->dist;
	}

	// Shouldn't happen but does sometimes
	while(bsp_PointContents(hull, node_num, mid) == CONTENTS_SOLID) {
		frac -= 0.1f;

		if(frac < 0) {
			trace->fraction = mid_frac;
			trace->point = mid;
			return false;
		}

		mid_frac = p1_frac + (p2_frac - p1_frac) * frac;

		float3 m = {0};
		float3 p1_f3 = Vector3ToFloatV(p1);
		float3 p2_f3 = Vector3ToFloatV(p2);
		for(u8 i = 0; i < 3; i++) m.v[i] = p1_f3.v[i] + frac*(p2_f3.v[i] - p1_f3.v[i]);

		mid = *(Vector3 *) m.v;
	}

	trace->fraction = mid_frac;
	trace->point = mid;

	return false;
}

Clip_Trace Clip_TraceEmpty() {
	Clip_Trace tr = (Clip_Trace) {0};
	tr.best_t = 1.0f;
	tr.dist = -FLT_MAX;

	return tr;
}

void clip_TraceNode(
		Bsp_Data *bsp,
		Clip_Trace *tr,
		int node_num,
		int model_num,
		float t0,
		float t1,
		Vector3 p0,
		Vector3 p1,
		Vector3 ext,
		Quaternion q
		) 
{

	if(tr->best_t <= t0) return;	// Already hit something closer

	if(node_num < 0) {
		int leaf = ~node_num;

		if(leaf)
			clip_TraceLeaf(bsp, tr, leaf, model_num, t0, t1, p0, p1, ext, q);

		return;
	}

	Bsp_Node *node = &bsp->nodes[node_num];
	Bsp_Plane *pl = &bsp->planes[node->plane];
	Vector3 norm = *(Vector3*)pl->normal;

	float d0 = Vector3DotProduct(norm, p0) - pl->dist;	
	float d1 = Vector3DotProduct(norm, p1) - pl->dist;	

	float offset = MinkowskiDiff(Vector3RotateByQuaternion(norm, q), ext);

	// Both in front
	if(d0 >= offset && d1 >= offset) { 
		clip_TraceNode(bsp, tr, node->children[0], model_num, t0, t1, p0, p1, ext, q); 
		return;
	}

	// Both behind
	if(d0 < -offset && d1 < -offset) {
		clip_TraceNode(bsp, tr, node->children[1], model_num, t0, t1, p0, p1, ext, q);	
		return;
	}

	int side = 0;
	float near_f = 1.0f, far_f = 0.0f;

	if(d0 < d1) {
		side = 1;
		near_f = (d0 - offset) / (d0 - d1);
		far_f  = (d0 + offset) / (d0 - d1);
	} else if (d0 > d1) {
		near_f = (d0 + offset) / (d0 - d1);
		far_f  = (d0 - offset) / (d0 - d1);
	}

	near_f = Clamp(near_f, 0.0f, 1.0f);
	far_f = Clamp(far_f, 0.0f, 1.0f);

	clip_TraceNode(bsp, tr, node->children[side], model_num, t0, Lerp(t0, t1, near_f), p0, Vector3Lerp(p0, p1, near_f), ext, q);
	clip_TraceNode(bsp, tr, node->children[side^1], model_num, Lerp(t0, t1, far_f), t1, Vector3Lerp(p0, p1, far_f), p1, ext, q);
}

void clip_TraceLeaf(
		Bsp_Data *bsp,
		Clip_Trace *tr,
		int leaf_num,
		int model_num,
		float t0,
		float t1,
		Vector3 p0,
		Vector3 p1,
		Vector3 ext,
		Quaternion q
		) 
{
	LeafBrushRef *ref = &bsp->brush_lists[model_num].refs[leaf_num];

	for(int i = 0; i < ref->num_brushes; i++) {
		Brush *brush = &bsp->brush_lists[model_num].brushes[ref->brushes[i]];
		clip_TraceBrush(bsp, tr, brush, ext, q);
	}
}

#define CLIP_EPS (1e-2f)

void clip_TraceBrush(Bsp_Data *bsp, Clip_Trace *tr, Brush *brush, Vector3 ext, Quaternion q) {
	float t_enter = -1.0f, t_exit = 1.0f;
	Vector3 normal = Vector3Zero();	
	bool starts_out = false;

	for(int i = 0; i < brush->num_planes; i++) {
		Plane *pl = &brush->planes[i]; 

		float offset = MinkowskiDiff(Vector3RotateByQuaternion(pl->normal, q), ext);
		float d0 = Vector3DotProduct(pl->normal, tr->p0) - pl->distance - offset;
		float d1 = Vector3DotProduct(pl->normal, tr->p1) - pl->distance - offset;

		if(d0 > 0) starts_out = true;
		// Moving away outside, miss
		if(d0 > 0 && (d1 >= CLIP_EPS || d1 >= d0)) {
			tr->end_solid = false;
			return;
		}
		// Plane is never crossed
		if(d0 <= 0 && d1 <= 0)
			continue;

		if(d0 > d1) {
			float t = fmaxf((d0 - CLIP_EPS) / (d0 - d1), 0.0f);
			if(t > t_enter) {
				t_enter = t;
				normal = pl->normal;
			}
		} else {
			float t = (d0 + CLIP_EPS) / (d0 - d1);
			if(t < t_exit) {
				t_exit = t;
			}
		}
	}

	if(!starts_out) {
		tr->start_solid = true;
		return;
	}

	if(t_enter > -1.0f && t_enter < t_exit && t_enter < tr->best_t) {
		tr->best_t = fmaxf(t_enter, 0.0f);
		tr->normal = normal;
		tr->end_solid = true;
	}
}

void clip_TraceWorld(Bsp_Data *bsp, Clip_Trace *tr, Vector3 p0, Vector3 p1, Vector3 ext, Vector3 trace_offset) {
	// Apply translation offset
	p0 = Vector3Add(p0, trace_offset);
	p1 = Vector3Add(p1, trace_offset);
	// Compute direction
	Vector3 dir = Vector3Subtract(p1, p0);

	tr->p0 = p0, tr->p1 = p1;
	float t0 = 0.0f, t1 = 1.0f;

	Quaternion q; 
	Entity *ent = NULL;

	for(u32 i = 0; i < bsp->num_models; i++) {
		bool skip = false;
		Vector3 loc0 = p0, loc1 = p1;
		q = QuaternionIdentity();

		// For non-worldspawn bsp models  
		if(i > 0) {
			ent = &ent_handler_GetInstance()->ents[bsp->brush_lists[i].ent];
			// Entities with noclip flag will not be traced against
			if(ent->ct.flags & CT_NOCLIP) skip = true;
			
			// Calculate local start and end points
			loc0 = Vector3Subtract(p0, ent->ct.origin);
			loc1 = Vector3Subtract(p1, ent->ct.origin);

			// Apply rotation   
			if(!QuaternionEquals(QuaternionIdentity(), ent->ct.qrot)) {
				q = ent->ct.qrot;
				loc0 = Vector3RotateByQuaternion(loc0, QuaternionInvert(q));
				loc1 = Vector3RotateByQuaternion(loc1, QuaternionInvert(q));
			}
		}

		if(skip) continue;

		tr->p0 = loc0, tr->p1 = loc1;
		Vector3 tr_start = loc0, tr_dest = loc1; 

		float prev_t = tr->best_t;
		clip_TraceNode(bsp, tr, bsp->models[i].head_nodes[0], i, t0, t1, tr_start, tr_dest, ext, q);

		if(tr->best_t < prev_t) {
			tr->point = Vector3Add(p0, Vector3Scale(dir, tr->best_t));
			tr->dist = Vector3Length(dir);
		
			if(!ent) continue; 
			if(QuaternionEquals(QuaternionIdentity(), ent->ct.qrot)) continue;

			// Compensate for rotation (only normal/direction of plane hit is changed)
			tr->normal = Vector3RotateByQuaternion(tr->normal, q);
		}
	}
}

