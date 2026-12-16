#pragma once

#include <float.h>
#include "raylib.h"
#include "raymath.h"
#include "common/nums.h"

#define WORLD_UP 		(Vector3) {  0,  0,  1 }
#define WORLD_DOWN 		(Vector3) {  0,  0, -1 }

// Plane primitive
typedef struct {
	Vector3 normal;
	float distance;

} Plane;

float PlaneDistance(Vector3 point, Plane plane);
u8 IntersectSegmentPlane(Vector3 a, Vector3 b, Plane plane, float *t, Vector3 *point);

Vector3 ClosestPointPlane(Vector3 q, Plane pl);

void BoxToPlanes(BoundingBox aabb, Plane *ptr);

// Triangle primitive
typedef struct {
	Vector3 vertices[3];
	Vector3 normal;
	
} Tri;

Vector3 BoxExtents(BoundingBox aabb);
Vector3 BoxCenter(BoundingBox aabb);

BoundingBox BoxEmpty();
BoundingBox BoxRecenter(BoundingBox aabb, Vector3 point);
BoundingBox BoxTranslate(BoundingBox aabb, Vector3 v);
BoundingBox BoxExpandToPoint(BoundingBox aabb, Vector3 point);
BoundingBox ExtentsToBox(Vector3 ext);
BoundingBox ExtentsToBoxAt(Vector3 ext, Vector3 point);

float BoxSurfaceArea(BoundingBox aabb);

// Collection of the eight vertices that make a box
typedef struct { Vector3 v[8]; } BoxPoints;
BoxPoints BoxGetPoints(BoundingBox aabb);

// Collection of six normals for each face of a box (always the same but sometimes helpful shorthand) 
typedef struct { Vector3 n[6]; } BoxNormals;
BoxNormals BoxGetNormals();

int IntersectSegmentHull(Vector3 p0, Vector3 p1, Plane *planes, u8 num_planes, float *t_in, float *t_out);

float MinkowskiDiff(Vector3 normal, Vector3 extents);

// Convert Trenchbroom 'mangle' to pitch, yaw, roll vector
Vector3 Tb_MangleToPYR(float p, float y, float r);

