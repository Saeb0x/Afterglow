#if !defined(AG_MATH_H)
#define AG_MATH_H

#include "Core/Types.h"

struct Vector2
{
	union
	{
		struct
		{
			real32 X;
			real32 Y;
		};

		struct
		{
			real32 U;
			real32 V;
		};

		real32 Data[2];
	};
};
typedef Vector2 Vec2;

struct Vector3
{
	union
	{
		struct
		{
			real32 X;
			real32 Y;
			real32 Z;
		};

		real32 Data[3];
	};
};
typedef Vector3 Vec3;

struct Vector4
{
	union
	{
		struct
		{
			real32 X;
			real32 Y;
			real32 Z;
			real32 W;
		};

		struct
		{
			real32 R;
			real32 G;
			real32 B;
			real32 A;
		};

		real32 Data[4];
	};
};
typedef Vector4 Vec4;

struct Matrix4
{
	real32 Data[16];
};
typedef Matrix4 Mat4;

// NOTE(saeb): Matrices are in column-major order.
inline Matrix4 OrthographicMatrix(real32 top, real32 left, real32 bottom, real32 right, real32 near,
								  real32 far)
{
	Matrix4 orthographicMatrix;

	orthographicMatrix.Data[0] = 2.0f / (right - left);
	orthographicMatrix.Data[1] = 0.0f;
	orthographicMatrix.Data[2] = 0.0f;
	orthographicMatrix.Data[3] = 0.0f;

	orthographicMatrix.Data[4] = 0.0f;
	orthographicMatrix.Data[5] = 2.0f / (top - bottom);
	orthographicMatrix.Data[6] = 0.0f;
	orthographicMatrix.Data[7] = 0.0f;

	orthographicMatrix.Data[8] = 0.0f;
	orthographicMatrix.Data[9] = 0.0f;
	orthographicMatrix.Data[10] = 2.0f / (near - far);
	orthographicMatrix.Data[11] = 0.0f;

	orthographicMatrix.Data[12] = (left + right) / (left - right);
	orthographicMatrix.Data[13] = (bottom + top) / (bottom - top);
	orthographicMatrix.Data[14] = (near + far) / (far - near);
	orthographicMatrix.Data[15] = 1.0f;

	return (orthographicMatrix);
};

#endif