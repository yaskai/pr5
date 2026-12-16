#pragma once

#include "common/nums.h"
#include "bsp.h"

int bsp_PointContents(Bsp_Hull *hull, int num, Vector3 point);

typedef struct {
	Bsp_Plane plane;

	Vector3 point;
	Vector3 normal;

	float distance;
	float fraction;

	bool start_solid;
	bool all_solid;
	bool in_open;
	bool in_water;

	bool hit;

} Bsp_TraceData;

// Returns empty Bsp_TraceData struct instance
Bsp_TraceData Bsp_TraceDataEmpty();

// Recursively trace segment through a bsp hull's clip nodes
bool bsp_RecursiveTraceEx(Bsp_Hull *hull, i32 node_num, float p1_frac, float p2_frac, Vector3 p1, Vector3 p2, Bsp_TraceData *trace);

typedef struct {
	Vector3 p0, p1;			// Start and end points

	Vector3 point;
	Vector3 normal;

	float best_t;			// 1.0f = no hit
	float dist;
	
	bool start_solid;
	bool end_solid;

} Clip_Trace;

Clip_Trace Clip_TraceEmpty();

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
		Vector3 offset
		);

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
		Vector3 offset
		);

void clip_TraceBrush(
		Bsp_Data *bsp,
		Clip_Trace *tr,
		Brush *brush,
		Vector3 ext,
		Vector3 offset
		);

void clip_TraceWorld(
		Bsp_Data *bsp,
		Clip_Trace *tr,
		Vector3 p0,
		Vector3 p1,
		Vector3 ext,
		Vector3 offset
		);

