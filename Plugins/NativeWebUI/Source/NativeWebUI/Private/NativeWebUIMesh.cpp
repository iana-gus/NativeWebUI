// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIMesh.h"

namespace
{
	/** True for lists of separate upright rectangles, such as text. Skips the outline search for the most common meshes. */
	bool IsRectangleList(const FNativeWebUIMesh& Mesh)
	{
		const int32 Num = Mesh.Vertices.Num();
		if (Num % 4 != 0 || Mesh.Indices.Num() != Num / 4 * 6)
		{
			return false;
		}
		for (int32 First = 0; First < Num; First += 4)
		{
			FBox2f Bounds(ForceInit);
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				Bounds += Mesh.Vertices[First + Corner].Position;
			}
			for (int32 Corner = 0; Corner < 4; ++Corner)
			{
				const FVector2f Position = Mesh.Vertices[First + Corner].Position;
				if ((Position.X != Bounds.Min.X && Position.X != Bounds.Max.X) || (Position.Y != Bounds.Min.Y && Position.Y != Bounds.Max.Y))
				{
					return false;
				}
			}
		}
		return true;
	}

	/**
	 * Gives each background its own group, and all other triangles group 0.
	 *
	 * RmlUi puts a box's background and border in one mesh, and the two meet along the same outline. Each needs its own fade
	 * there, while seams within a border must not fade. Backgrounds are recognisable as triangle fans that share no vertices.
	 */
	TArray<int32> GroupTriangles(const TArray<int32>& Indices)
	{
		const int32 NumTriangles = Indices.Num() / 3;
		TArray<int32> Groups;
		Groups.SetNumZeroed(NumTriangles);
		for (int32 First = 0; First < NumTriangles;)
		{
			const int32 Apex = Indices[First * 3];
			int32 Count = 0;
			while (First + Count < NumTriangles)
			{
				const int32* Triangle = &Indices[(First + Count) * 3];
				if (Triangle[0] != Apex || Triangle[1] != Apex + Count + 2 || Triangle[2] != Apex + Count + 1)
				{
					break;
				}
				++Count;
			}

			const int32 Next = First + Count;
			const bool bSeparate = Next == NumTriangles
				|| FMath::Min3(Indices[Next * 3], Indices[Next * 3 + 1], Indices[Next * 3 + 2]) > Apex + Count + 1;
			for (int32 Triangle = First; bSeparate && Triangle < Next; ++Triangle)
			{
				Groups[Triangle] = Apex + 1;
			}
			First += FMath::Max(Count, 1);
		}
		return Groups;
	}

	struct FOutlineEdge
	{
		int32 Start;
		int32 End;
		int32 Opposite;
	};
}

void FNativeWebUIMesh::SmoothOutlines()
{
	if (IsRectangleList(*this))
	{
		return;
	}

	// Vertices at the same position within a group act as one point, so colour seams are not mistaken for outlines.
	TMap<FIntVector, int32> Points;
	TArray<int32> PointOf;
	PointOf.Init(INDEX_NONE, Vertices.Num());
	TMap<FIntPoint, FOutlineEdge> Outline;
	const TArray<int32> Groups = GroupTriangles(Indices);
	for (int32 Triangle = 0; Triangle < Groups.Num(); ++Triangle)
	{
		const int32* Corners = &Indices[Triangle * 3];
		for (int32 Corner = 0; Corner < 3; ++Corner)
		{
			const FVector2f Position = Vertices[Corners[Corner]].Position * 64.0f;
			const FIntVector Key(FMath::RoundToInt32(Position.X), FMath::RoundToInt32(Position.Y), Groups[Triangle]);
			PointOf[Corners[Corner]] = Points.FindOrAdd(Key, Points.Num());
		}
		const int32 A = PointOf[Corners[0]], B = PointOf[Corners[1]], C = PointOf[Corners[2]];
		if (A == B || B == C || C == A)
		{
			continue;
		}
		for (int32 Corner = 0; Corner < 3; ++Corner)
		{
			const FOutlineEdge Edge{ Corners[Corner], Corners[(Corner + 1) % 3], Corners[(Corner + 2) % 3] };
			const FIntPoint Key(FMath::Min(PointOf[Edge.Start], PointOf[Edge.End]), FMath::Max(PointOf[Edge.Start], PointOf[Edge.End]));
			if (Outline.Remove(Key) == 0) // An edge used by two triangles is inside the shape.
			{
				Outline.Add(Key, Edge);
			}
		}
	}

	bool bNeedsSmoothing = false;
	TArray<FVector2f> Offsets;
	Offsets.Init(FVector2f::ZeroVector, Points.Num());
	for (const TPair<FIntPoint, FOutlineEdge>& Pair : Outline)
	{
		const FVector2f Start = Vertices[Pair.Value.Start].Position;
		const FVector2f Along = Vertices[Pair.Value.End].Position - Start;
		bNeedsSmoothing |= FMath::Abs(Along.X) > 0.05f && FMath::Abs(Along.Y) > 0.05f;

		FVector2f Outward = FVector2f(Along.Y, -Along.X).GetSafeNormal();
		if (FVector2f::DotProduct(Outward, Vertices[Pair.Value.Opposite].Position - Start) > 0.0f)
		{
			Outward = -Outward;
		}
		Offsets[Pair.Key.X] += Outward;
		Offsets[Pair.Key.Y] += Outward;
	}
	if (!bNeedsSmoothing)
	{
		return;
	}

	// Dividing the summed normals by their squared length moves both adjoining edges by exactly half a pixel.
	for (FVector2f& Offset : Offsets)
	{
		Offset /= FMath::Max(Offset.SizeSquared(), 0.5f);
	}

	const int32 NumOriginal = Vertices.Num();
	TArray<int32> OuterOf;
	OuterOf.Init(INDEX_NONE, NumOriginal);
	const auto GetOuter = [&](int32 Index) {
		if (OuterOf[Index] == INDEX_NONE)
		{
			FNativeWebUIVertex Outer = Vertices[Index];
			Outer.Position += Offsets[PointOf[Index]];
			Outer.Color = FColor::Transparent;
			OuterOf[Index] = Vertices.Add(Outer);
		}
		return OuterOf[Index];
	};
	for (const TPair<FIntPoint, FOutlineEdge>& Pair : Outline)
	{
		const int32 Start = Pair.Value.Start;
		const int32 End = Pair.Value.End;
		const int32 OuterStart = GetOuter(Start);
		const int32 OuterEnd = GetOuter(End);
		Indices.Append({ Start, End, OuterEnd, Start, OuterEnd, OuterStart });
	}
	for (int32 Index = 0; Index < NumOriginal; ++Index)
	{
		if (PointOf[Index] != INDEX_NONE)
		{
			Vertices[Index].Position -= Offsets[PointOf[Index]];
		}
	}
}
