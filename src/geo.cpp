#include <raylib.h>
#include <raymath.h>
#include <string.h>
#include "geo.h"

// Signed plane distance 
float PlaneDistance(Vector3 point, Plane plane) {
	return Vector3DotProduct(plane.normal, point) - plane.distance;
}

u8 IntersectSegmentPlane(Vector3 a, Vector3 b, Plane plane, float *t, Vector3 *point) {
	Vector3 ab = Vector3Subtract(b, a);
	*t = (plane.distance - (Vector3DotProduct(plane.normal, a))) / (Vector3DotProduct(plane.normal, ab));

	if(*t >= 0.0f && *t <= 1.0f) {
		Vector3 vt; 
		memset(&vt, *t, sizeof(Vector3));
		*point = Vector3Multiply(Vector3Add(vt, a), ab);
		return 1;
	}

	return 0;
}

Vector3 ClosestPointPlane(Vector3 q, Plane pl) {
	float t = (Vector3DotProduct(pl.normal, q) - pl.distance) / Vector3DotProduct(pl.normal, pl.normal);
	return Vector3Subtract(q, Vector3Scale(pl.normal, t));
}

// Create a set of six planes from a bounding box and copy them to pointer
void BoxToPlanes(BoundingBox aabb, Plane *ptr) {
	Plane planes[6];

	BoxNormals normals = BoxGetNormals();

	float distances[6];
	memcpy(distances, &aabb, sizeof(BoundingBox));
	
	for(u8 i = 0; i < 6; i++) {
		if(i < 3) distances[i] *= -1;
		planes[i] = (Plane) { .normal = normals.n[i], .distance = distances[i] };
	}

	memcpy(ptr, planes, sizeof(planes));
} 

// Vector representing the length of each axis of given bounding box
Vector3 BoxExtents(BoundingBox aabb) {
	return Vector3Subtract(aabb.max, aabb.min);
}

// Center of given box
Vector3 BoxCenter(BoundingBox aabb) {
	return Vector3Subtract(aabb.max, Vector3Scale(BoxExtents(aabb), 0.5f));
}

// "Empty" bounding box, impossible to intersect with
BoundingBox BoxEmpty() {
	return (BoundingBox) { .min = Vector3Scale(Vector3One(), FLT_MAX), .max = Vector3Scale(Vector3One(), -FLT_MAX) };
}

// Move a box by setting it's origion to a given point
BoundingBox BoxRecenter(BoundingBox aabb, Vector3 point) {
	Vector3 ext = BoxExtents(aabb);
	return (BoundingBox) { .min = Vector3Add(point, Vector3Scale(ext, -0.5f)), .max = Vector3Add(point, Vector3Scale(ext, 0.5f)) };
}

// Box translated/moved by vector 
BoundingBox BoxTranslate(BoundingBox aabb, Vector3 v) {
	Vector3 point = Vector3Add(BoxCenter(aabb), v);	
	return BoxRecenter(aabb, point);	
}

// Expand bounding box to fit a point in space
BoundingBox BoxExpandToPoint(BoundingBox aabb, Vector3 point) {
	return (BoundingBox) { .min = Vector3Min(aabb.min, point), .max = Vector3Max(aabb.max, point) };
}

// Create a bounding box at origin { 0, 0, 0 } from extents
BoundingBox ExtentsToBox(Vector3 ext) {
	Vector3 min = Vector3Scale(ext, -0.5f);
	Vector3 max = Vector3Scale(ext,  0.5f);
	return (BoundingBox) { .min = min, .max = max };
}

BoundingBox ExtentsToBoxAt(Vector3 ext, Vector3 point) {
	BoundingBox box = ExtentsToBox(ext);
	return BoxRecenter(box, point);
}

float BoxSurfaceArea(BoundingBox aabb) {
	Vector3 d = Vector3Subtract(aabb.max, aabb.min); 
	return 2.0f * (d.x * d.y + d.y * d.z + d.z * d.x);
}

// Get vertices of given box
BoxPoints BoxGetPoints(BoundingBox aabb) {
	BoxPoints points = (BoxPoints) {0};

	for(u8 i = 0; i < 8; i++) {
		points.v[i].x = (i & 0x01) ? aabb.min.x : aabb.max.x;
		points.v[i].y = (i & 0x02) ? aabb.min.y : aabb.max.y;
		points.v[i].z = (i & 0x04) ? aabb.min.z : aabb.max.z;
	}

	return points;
}

// Get face normals for (any) AABB
BoxNormals BoxGetNormals() {
	BoxNormals normals = (BoxNormals) {0};

	for(u8 i = 0; i < 3; i++) {
		normals.n[i].x = (1 << i & 0x01) ? -1 : 0;
		normals.n[i].y = (1 << i & 0x02) ? -1 : 0;
		normals.n[i].z = (1 << i & 0x04) ? -1 : 0;
		normals.n[i+3] = Vector3Negate(normals.n[i]);
	}

	return normals;
}

int IntersectSegmentHull(Vector3 p0, Vector3 p1, Plane *planes, u8 num_planes, float *t_in, float *t_out) {
	// Comput direction vector for segment 
	Vector3 delta = Vector3Subtract(p1, p0);
	
	// Set initial interval to being the entire segment.
	// For a ray, t_out should be set to -FLT_MAX
	*t_in = 0.0f;
	*t_out = 1.0f;

	// Intersect segment against each plane
	for(u8 i = 0; i < num_planes; i++) {
		float denom = Vector3DotProduct(planes[i].normal, delta);
		float dist = planes[i].distance - Vector3DotProduct(planes[i].normal, p0);  

		// Test if segment runs parallel to the plane
		if(denom == 0.0f) {
			// If parallel, return no intersection if segment lies outside plane  
			if(dist > 0.0f) return 0;
		} else {
			// Compute parameterized t value for the intersection with current plane
			float t = dist / denom;
			if(denom < 0.0f) {
				// When entering halfspace, update t_in if t is larger
				if(t > *t_in) *t_in = t;
			} else {
				// When exiting halfspace, update t_out if t is smaller 
				if(t < *t_out) *t_out = t;
			}
		}
		// Exit returning no intersection if intersection becomes empty 
		if(*t_in > *t_out) return 0;
	}
	// A nonzero logical intersection, so the segment does intersect
	return 1;
}

float MinkowskiDiff(Vector3 normal, Vector3 extents) {
	Vector3 h = Vector3Scale(extents, 0.5f);
	return (fabsf(normal.x) * h.x + fabsf(normal.y) * h.y + fabsf(normal.z) * h.z);
}

// Convert Trenchbroom 'mangle' to pitch, yaw, roll vector
Vector3 Tb_MangleToPYR(float p, float y, float r) {
	return (Vector3) { -p*DEG2RAD, y*DEG2RAD, r*DEG2RAD };
}

