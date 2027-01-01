#include "LiminalSpaceMeshCleaner.h"
#include "LiminalSpace.h"

namespace
{
	constexpr double GridScale = 20.0;  // 0.05 cm quantization for rectangle edges
	constexpr double PlaneScale = 10.0; // 0.1 cm quantization for plane grouping
	constexpr double BoxEps = 0.08;     // cm tolerance for solid-box plane contact
	constexpr double PieceEps = 0.02;   // cm tolerance for clipped piece edges

	// Solids (axis-aligned boxes) of the building currently being built; used as occluders for 3D face clipping.
	TArray<FBox> GSolidBoxes;
	bool GCollectingSolids = false;

	struct FRawQuad
	{
		FVector P[4];
		FVector N;
		FVector2D UV[4];
	};

	struct FPlaneRect
	{
		int32 U0 = 0;
		int32 U1 = 0;
		int32 V0 = 0;
		int32 V1 = 0;
		int32 Sign = 1;
		double Area = 0.0;
	};

	struct FOutRect
	{
		int32 U0 = 0;
		int32 U1 = 0;
		int32 V0 = 0;
		int32 V1 = 0;
		int32 Sign = 1;
	};

	struct FPlaneGroup
	{
		int32 Axis = 0;
		double PlaneCoord = 0.0;
		TArray<FPlaneRect> Rects;
	};

	FORCEINLINE int32 UVAxis(int32 Axis)
	{
		return (Axis == 0) ? 1 : 0; // U = Y for X planes, X for Y/Z planes
	}

	FORCEINLINE int32 VVAxis(int32 Axis)
	{
		return (Axis == 2) ? 1 : 2; // V = Y for Z planes, Z otherwise
	}

	FVector MakePos(int32 Axis, double Plane, double U, double V)
	{
		if (Axis == 0) { return FVector(Plane, U, V); }
		if (Axis == 1) { return FVector(U, Plane, V); }
		return FVector(U, V, Plane);
	}

	FVector MakeNormal(int32 Axis, int32 Sign)
	{
		FVector N(0.0, 0.0, 0.0);
		N[Axis] = static_cast<double>(Sign);
		return N;
	}

	// Emit one axis-aligned rectangle with the winding convention verified for M_RoomSurface:
	// front face must match the vertex normal (Dir 1 +X, 2 +Y, 3 -X, 4 -Y, 5 +Z, 0 -Z).
	void AppendOrientedQuad(
		int32 Axis, int32 Sign, double Plane, double U0, double U1, double V0, double V1,
		TArray<FVector>& OutVerts, TArray<FVector>& OutNormals, TArray<FVector2D>& OutUVs, TArray<int32>& OutTris)
	{
		const FVector N = MakeNormal(Axis, Sign);
		FVector P0, P1, P2, P3;
		if (Axis == 0)
		{
			if (Sign > 0)
			{
				P0 = MakePos(0, Plane, U0, V0); P1 = MakePos(0, Plane, U0, V1); P2 = MakePos(0, Plane, U1, V1); P3 = MakePos(0, Plane, U1, V0);
			}
			else
			{
				P0 = MakePos(0, Plane, U0, V0); P1 = MakePos(0, Plane, U1, V0); P2 = MakePos(0, Plane, U1, V1); P3 = MakePos(0, Plane, U0, V1);
			}
		}
		else if (Axis == 1)
		{
			if (Sign > 0)
			{
				P0 = MakePos(1, Plane, U0, V0); P1 = MakePos(1, Plane, U1, V0); P2 = MakePos(1, Plane, U1, V1); P3 = MakePos(1, Plane, U0, V1);
			}
			else
			{
				P0 = MakePos(1, Plane, U0, V0); P1 = MakePos(1, Plane, U0, V1); P2 = MakePos(1, Plane, U1, V1); P3 = MakePos(1, Plane, U1, V0);
			}
		}
		else
		{
			if (Sign > 0)
			{
				P0 = MakePos(2, Plane, U0, V0); P1 = MakePos(2, Plane, U0, V1); P2 = MakePos(2, Plane, U1, V1); P3 = MakePos(2, Plane, U1, V0);
			}
			else
			{
				P0 = MakePos(2, Plane, U0, V0); P1 = MakePos(2, Plane, U1, V0); P2 = MakePos(2, Plane, U1, V1); P3 = MakePos(2, Plane, U0, V1);
			}
		}

		const int32 Base = OutVerts.Num();
		OutVerts.Add(P0); OutVerts.Add(P1); OutVerts.Add(P2); OutVerts.Add(P3);
		OutNormals.Add(N); OutNormals.Add(N); OutNormals.Add(N); OutNormals.Add(N);
		// Uniform world-aligned UVs for themed textured surfaces: 1 UV unit = 100 cm on every wall/floor/ceiling
		// (X planes: (Y,Z), Y planes: (X,Z), Z planes: (X,Y)) so texel density is identical on all quads.
		const FVector QuadP[4] = { P0, P1, P2, P3 };
		for (int32 k = 0; k < 4; ++k)
		{
			double UVx, UVy;
			if (Axis == 0)
			{
				UVx = QuadP[k].Y / 100.0;
				UVy = QuadP[k].Z / 100.0;
			}
			else if (Axis == 1)
			{
				UVx = QuadP[k].X / 100.0;
				UVy = QuadP[k].Z / 100.0;
			}
			else
			{
				UVx = QuadP[k].X / 100.0;
				UVy = QuadP[k].Y / 100.0;
			}
			OutUVs.Add(FVector2D(UVx, UVy));
		}
		OutTris.Add(Base); OutTris.Add(Base + 1); OutTris.Add(Base + 2);
		OutTris.Add(Base); OutTris.Add(Base + 2); OutTris.Add(Base + 3);
	}
}

void ULiminalSpaceMeshCleaner::BeginSolidCollection()
{
	GSolidBoxes.Reset();
	GCollectingSolids = true;
}

void ULiminalSpaceMeshCleaner::RecordSolidBox(double X0, double X1, double Y0, double Y1, double Z0, double Z1)
{
	if (!GCollectingSolids)
	{
		return;
	}
	const double MinX = FMath::Min(X0, X1), MaxX = FMath::Max(X0, X1);
	const double MinY = FMath::Min(Y0, Y1), MaxY = FMath::Max(Y0, Y1);
	const double MinZ = FMath::Min(Z0, Z1), MaxZ = FMath::Max(Z0, Z1);
	if (MaxX - MinX < 0.01 || MaxY - MinY < 0.01 || MaxZ - MinZ < 0.01)
	{
		return;
	}
	GSolidBoxes.Emplace(FVector(MinX, MinY, MinZ), FVector(MaxX, MaxY, MaxZ));
}

void ULiminalSpaceMeshCleaner::EndSolidCollection()
{
	GCollectingSolids = false;
}

void ULiminalSpaceMeshCleaner::CleanAxisAlignedMesh(
	TArray<FVector>& Vertices, TArray<FVector>& Normals, TArray<FVector2D>& UVs, TArray<int32>& Triangles)
{
	// Only quad soup produced by AddMeshQuad (4 vertices + 6 triangle indices per quad) is supported.
	if (Vertices.Num() == 0 || Normals.Num() != Vertices.Num() || UVs.Num() != Vertices.Num())
	{
		return;
	}
	if ((Vertices.Num() % 4) != 0 || Triangles.Num() != (Vertices.Num() / 4) * 6)
	{
		return;
	}
	const int32 NumQuads = Vertices.Num() / 4;

	TMap<uint64, FPlaneGroup> Groups;
	TArray<FRawQuad> RawQuads;

	for (int32 q = 0; q < NumQuads; ++q)
	{
		const int32 Base = q * 4;
		FVector P[4] = { Vertices[Base], Vertices[Base + 1], Vertices[Base + 2], Vertices[Base + 3] };
		const FVector N = Normals[Base].GetSafeNormal();
		const int32 Axis = (FMath::Abs(N.X) >= FMath::Abs(N.Y) && FMath::Abs(N.X) >= FMath::Abs(N.Z)) ? 0
			: ((FMath::Abs(N.Y) >= FMath::Abs(N.Z)) ? 1 : 2);
		const double MaxComp = FMath::Abs(N[Axis]);
		bool bAxisAligned = MaxComp > 0.99;
		if (bAxisAligned)
		{
			for (int32 a = 0; a < 3; ++a)
			{
				if (a != Axis && FMath::Abs(N[a]) > 0.01)
				{
					bAxisAligned = false;
				}
			}
		}
		// verify all corners share the plane coordinate and form a rectangle (edges along the two world axes)
		double PlaneCoord = P[0][Axis];
		if (bAxisAligned)
		{
			for (int32 k = 1; k < 4; ++k)
			{
				if (FMath::Abs(P[k][Axis] - PlaneCoord) > 0.1)
				{
					bAxisAligned = false;
				}
			}
		}
		if (!bAxisAligned)
		{
			FRawQuad Raw;
			for (int32 k = 0; k < 4; ++k)
			{
				Raw.P[k] = P[k];
				Raw.UV[k] = UVs[Base + k];
			}
			Raw.N = N;
			RawQuads.Add(Raw);
			continue;
		}

		const int32 UAxis = UVAxis(Axis);
		const int32 VAxis = VVAxis(Axis);
		double UMin = P[0][UAxis], UMax = P[0][UAxis];
		double VMin = P[0][VAxis], VMax = P[0][VAxis];
		for (int32 k = 1; k < 4; ++k)
		{
			UMin = FMath::Min(UMin, P[k][UAxis]);
			UMax = FMath::Max(UMax, P[k][UAxis]);
			VMin = FMath::Min(VMin, P[k][VAxis]);
			VMax = FMath::Max(VMax, P[k][VAxis]);
		}
		const int32 U0 = FMath::RoundToInt(UMin * GridScale);
		const int32 U1 = FMath::RoundToInt(UMax * GridScale);
		const int32 V0 = FMath::RoundToInt(VMin * GridScale);
		const int32 V1 = FMath::RoundToInt(VMax * GridScale);
		if (U1 <= U0 || V1 <= V0)
		{
			continue; // degenerate
		}

		const int32 PlaneKeyInt = FMath::RoundToInt(PlaneCoord * PlaneScale);
		const uint64 Key = (static_cast<uint64>(Axis + 1) << 56)
			^ (static_cast<uint64>(static_cast<uint32>(PlaneKeyInt + 100000000)));
		FPlaneGroup* Group = Groups.Find(Key);
		if (!Group)
		{
			FPlaneGroup NewGroup;
			NewGroup.Axis = Axis;
			NewGroup.PlaneCoord = PlaneCoord;
			Group = &Groups.Add(Key, NewGroup);
		}
		FPlaneRect Rect;
		Rect.U0 = U0; Rect.U1 = U1; Rect.V0 = V0; Rect.V1 = V1;
		Rect.Sign = (N[Axis] >= 0.0) ? 1 : -1;
		Rect.Area = static_cast<double>(U1 - U0) * static_cast<double>(V1 - V0);
		Group->Rects.Add(Rect);
	}

	TArray<FVector> OutVerts;
	TArray<FVector> OutNormals;
	TArray<FVector2D> OutUVs;
	TArray<int32> OutTris;
	OutVerts.Reserve(Vertices.Num());
	OutNormals.Reserve(Normals.Num());
	OutUVs.Reserve(UVs.Num());
	OutTris.Reserve(Triangles.Num());

	// Clean every plane independently: union coverage into non-overlapping rectangles, one face per point.
	for (TPair<uint64, FPlaneGroup>& Pair : Groups)
	{
		FPlaneGroup& Group = Pair.Value;
		if (Group.Rects.Num() == 0)
		{
			continue;
		}
		TArray<int32> Us;
		TArray<int32> Vs;
		Us.Reserve(Group.Rects.Num() * 2);
		Vs.Reserve(Group.Rects.Num() * 2);
		for (const FPlaneRect& R : Group.Rects)
		{
			Us.Add(R.U0); Us.Add(R.U1);
			Vs.Add(R.V0); Vs.Add(R.V1);
		}
		Us.Sort();
		Vs.Sort();
		for (int32 i = Us.Num() - 1; i > 0; --i)
		{
			if (Us[i] == Us[i - 1]) { Us.RemoveAt(i); }
		}
		for (int32 i = Vs.Num() - 1; i > 0; --i)
		{
			if (Vs[i] == Vs[i - 1]) { Vs.RemoveAt(i); }
		}
		if (Us.Num() < 2 || Vs.Num() < 2)
		{
			continue;
		}
		const int32 NU = Us.Num() - 1;
		const int32 NV = Vs.Num() - 1;
		TMap<int32, int32> UIndex;
		TMap<int32, int32> VIndex;
		for (int32 i = 0; i < Us.Num(); ++i) { UIndex.Add(Us[i], i); }
		for (int32 i = 0; i < Vs.Num(); ++i) { VIndex.Add(Vs[i], i); }

		TArray<int32> BestRect;
		TArray<double> BestArea;
		BestRect.Init(-1, NU * NV);
		BestArea.Init(-1.0, NU * NV);
		for (int32 ri = 0; ri < Group.Rects.Num(); ++ri)
		{
			const FPlaneRect& R = Group.Rects[ri];
			const int32 IU0 = UIndex[R.U0];
			const int32 IU1 = UIndex[R.U1];
			const int32 IV0 = VIndex[R.V0];
			const int32 IV1 = VIndex[R.V1];
			for (int32 iv = IV0; iv < IV1; ++iv)
			{
				for (int32 iu = IU0; iu < IU1; ++iu)
				{
					const int32 Cell = iv * NU + iu;
					if (R.Area > BestArea[Cell])
					{
						BestArea[Cell] = R.Area;
						BestRect[Cell] = ri;
					}
				}
			}
		}

		// Greedy merge of occupied cells into rectangles with a uniform normal sign.
		struct FRun { int32 U0; int32 U1; int32 Sign; };
		TArray<FOutRect> OutRects;
		TMap<uint64, int32> PrevActive;
		for (int32 iv = 0; iv < NV; ++iv)
		{
			TArray<FRun> Runs;
			for (int32 iu = 0; iu < NU;)
			{
				const int32 Cell = BestRect[iv * NU + iu];
				if (Cell < 0)
				{
					++iu;
					continue;
				}
				const int32 Sign = Group.Rects[Cell].Sign;
				const int32 Start = iu;
				++iu;
				while (iu < NU)
				{
					const int32 C2 = BestRect[iv * NU + iu];
					if (C2 < 0 || Group.Rects[C2].Sign != Sign)
					{
						break;
					}
					++iu;
				}
				FRun Run; Run.U0 = Start; Run.U1 = iu; Run.Sign = Sign;
				Runs.Add(Run);
			}
			TMap<uint64, int32> CurActive;
			for (const FRun& Run : Runs)
			{
				const uint64 RunKey = (static_cast<uint64>(static_cast<uint32>(Run.U0)) << 33)
					^ (static_cast<uint64>(static_cast<uint32>(Run.U1)) << 1)
					^ static_cast<uint64>(Run.Sign > 0 ? 1 : 0);
				int32 Existing = -1;
				if (const int32* Found = PrevActive.Find(RunKey))
				{
					Existing = *Found;
					OutRects[Existing].V1 = Vs[iv + 1];
				}
				if (Existing < 0)
				{
					FOutRect NewRect;
					NewRect.U0 = Us[Run.U0]; NewRect.U1 = Us[Run.U1];
					NewRect.V0 = Vs[iv]; NewRect.V1 = Vs[iv + 1];
					NewRect.Sign = Run.Sign;
					Existing = OutRects.Add(NewRect);
				}
				CurActive.Add(RunKey, Existing);
			}
			PrevActive = MoveTemp(CurActive);
		}

		struct FPiece { double U0; double U1; double V0; double V1; };
		struct FClipped { int32 U0; int32 U1; int32 V0; int32 V1; int32 Sign; };
		const int32 UAxis = UVAxis(Group.Axis);
		const int32 VAxis = VVAxis(Group.Axis);
		const double Plane = Group.PlaneCoord;
		TArray<FClipped> Clipped;
		for (const FOutRect& R : OutRects)
		{
			const double RU0 = static_cast<double>(R.U0) / GridScale;
			const double RU1 = static_cast<double>(R.U1) / GridScale;
			const double RV0 = static_cast<double>(R.V0) / GridScale;
			const double RV1 = static_cast<double>(R.V1) / GridScale;
			TArray<FPiece> Pieces;
			Pieces.Add({ RU0, RU1, RV0, RV1 });

			// 3D box-union clipping: a solid box hides face parts on the front side of the face
			// when it touches/crosses the face plane and extends into the front half-space.
			for (const FBox& Box : GSolidBoxes)
			{
				const double MinA = Box.Min[Group.Axis];
				const double MaxA = Box.Max[Group.Axis];
				const bool bHides = (R.Sign > 0)
					? (MinA <= Plane + BoxEps && MaxA > Plane + BoxEps)
					: (MaxA >= Plane - BoxEps && MinA < Plane - BoxEps);
				if (!bHides)
				{
					continue;
				}
				const double HU0 = Box.Min[UAxis];
				const double HU1 = Box.Max[UAxis];
				const double HV0 = Box.Min[VAxis];
				const double HV1 = Box.Max[VAxis];
				for (int32 pi = Pieces.Num() - 1; pi >= 0; --pi)
				{
					const FPiece Pc = Pieces[pi];
					const double IU0 = FMath::Max(Pc.U0, HU0);
					const double IU1 = FMath::Min(Pc.U1, HU1);
					const double IV0 = FMath::Max(Pc.V0, HV0);
					const double IV1 = FMath::Min(Pc.V1, HV1);
					if (IU1 <= IU0 + PieceEps || IV1 <= IV0 + PieceEps)
					{
						continue;
					}
					if (IU0 <= Pc.U0 + PieceEps && IU1 >= Pc.U1 - PieceEps && IV0 <= Pc.V0 + PieceEps && IV1 >= Pc.V1 - PieceEps)
					{
						Pieces.RemoveAt(pi);
						continue;
					}
					Pieces.RemoveAt(pi);
					if (IV0 > Pc.V0 + PieceEps) { Pieces.Add({ Pc.U0, Pc.U1, Pc.V0, IV0 }); }
					if (IV1 < Pc.V1 - PieceEps) { Pieces.Add({ Pc.U0, Pc.U1, IV1, Pc.V1 }); }
					if (IU0 > Pc.U0 + PieceEps) { Pieces.Add({ Pc.U0, IU0, IV0, IV1 }); }
					if (IU1 < Pc.U1 - PieceEps) { Pieces.Add({ IU1, Pc.U1, IV0, IV1 }); }
				}
				if (Pieces.Num() == 0)
				{
					break;
				}
			}
			for (const FPiece& Pc : Pieces)
			{
				const int32 PU0 = FMath::RoundToInt(Pc.U0 * GridScale);
				const int32 PU1 = FMath::RoundToInt(Pc.U1 * GridScale);
				const int32 PV0 = FMath::RoundToInt(Pc.V0 * GridScale);
				const int32 PV1 = FMath::RoundToInt(Pc.V1 * GridScale);
				if (PU1 > PU0 && PV1 > PV0)
				{
					FClipped C;
					C.U0 = PU0; C.U1 = PU1; C.V0 = PV0; C.V1 = PV1; C.Sign = R.Sign;
					Clipped.Add(C);
				}
			}
		}

		if (Clipped.Num() == 0)
		{
			continue;
		}
		// Re-merge the clipped pieces of this plane into fewer non-overlapping rectangles.
		TArray<int32> CUs;
		TArray<int32> CVs;
		CUs.Reserve(Clipped.Num() * 2);
		CVs.Reserve(Clipped.Num() * 2);
		for (const FClipped& C : Clipped)
		{
			CUs.Add(C.U0); CUs.Add(C.U1);
			CVs.Add(C.V0); CVs.Add(C.V1);
		}
		CUs.Sort();
		CVs.Sort();
		for (int32 i = CUs.Num() - 1; i > 0; --i)
		{
			if (CUs[i] == CUs[i - 1]) { CUs.RemoveAt(i); }
		}
		for (int32 i = CVs.Num() - 1; i > 0; --i)
		{
			if (CVs[i] == CVs[i - 1]) { CVs.RemoveAt(i); }
		}
		if (CUs.Num() < 2 || CVs.Num() < 2)
		{
			continue;
		}
		const int32 CNU = CUs.Num() - 1;
		const int32 CNV = CVs.Num() - 1;
		TMap<int32, int32> CUIndex;
		TMap<int32, int32> CVIndex;
		for (int32 i = 0; i < CUs.Num(); ++i) { CUIndex.Add(CUs[i], i); }
		for (int32 i = 0; i < CVs.Num(); ++i) { CVIndex.Add(CVs[i], i); }
		TArray<int32> CellSign;
		CellSign.Init(0, CNU * CNV);
		for (const FClipped& C : Clipped)
		{
			const int32 IU0 = CUIndex[C.U0], IU1 = CUIndex[C.U1];
			const int32 IV0 = CVIndex[C.V0], IV1 = CVIndex[C.V1];
			for (int32 iv = IV0; iv < IV1; ++iv)
			{
				for (int32 iu = IU0; iu < IU1; ++iu)
				{
					CellSign[iv * CNU + iu] = C.Sign;
				}
			}
		}
		struct FCRun { int32 U0; int32 U1; int32 Sign; };
		TMap<uint64, int32> PrevActive2;
		TArray<FOutRect> Merged;
		for (int32 iv = 0; iv < CNV; ++iv)
		{
			TArray<FCRun> Runs;
			for (int32 iu = 0; iu < CNU;)
			{
				const int32 Sign = CellSign[iv * CNU + iu];
				if (Sign == 0)
				{
					++iu;
					continue;
				}
				const int32 Start = iu;
				++iu;
				while (iu < CNU && CellSign[iv * CNU + iu] == Sign)
				{
					++iu;
				}
				FCRun Run; Run.U0 = Start; Run.U1 = iu; Run.Sign = Sign;
				Runs.Add(Run);
			}
			TMap<uint64, int32> CurActive;
			for (const FCRun& Run : Runs)
			{
				const uint64 RunKey = (static_cast<uint64>(static_cast<uint32>(Run.U0)) << 33)
					^ (static_cast<uint64>(static_cast<uint32>(Run.U1)) << 1)
					^ static_cast<uint64>(Run.Sign > 0 ? 1 : 0);
				int32 Existing = -1;
				if (const int32* Found = PrevActive2.Find(RunKey))
				{
					Existing = *Found;
					Merged[Existing].V1 = CVs[iv + 1];
				}
				if (Existing < 0)
				{
					FOutRect NewRect;
					NewRect.U0 = CUs[Run.U0]; NewRect.U1 = CUs[Run.U1];
					NewRect.V0 = CVs[iv]; NewRect.V1 = CVs[iv + 1];
					NewRect.Sign = Run.Sign;
					Existing = Merged.Add(NewRect);
				}
				CurActive.Add(RunKey, Existing);
			}
			PrevActive2 = MoveTemp(CurActive);
		}
		for (const FOutRect& R : Merged)
		{
			AppendOrientedQuad(Group.Axis, R.Sign, Plane,
				static_cast<double>(R.U0) / GridScale, static_cast<double>(R.U1) / GridScale,
				static_cast<double>(R.V0) / GridScale, static_cast<double>(R.V1) / GridScale,
				OutVerts, OutNormals, OutUVs, OutTris);
		}
	}

	// Pass through non-axis-aligned quads untouched.
	for (const FRawQuad& Raw : RawQuads)
	{
		const int32 Base = OutVerts.Num();
		for (int32 k = 0; k < 4; ++k)
		{
			OutVerts.Add(Raw.P[k]);
			OutNormals.Add(Raw.N);
			OutUVs.Add(Raw.UV[k]);
		}
		OutTris.Add(Base); OutTris.Add(Base + 1); OutTris.Add(Base + 2);
		OutTris.Add(Base); OutTris.Add(Base + 2); OutTris.Add(Base + 3);
	}

	Vertices = MoveTemp(OutVerts);
	Normals = MoveTemp(OutNormals);
	UVs = MoveTemp(OutUVs);
	Triangles = MoveTemp(OutTris);
	UE_LOG(LogLiminalSpace, Log, TEXT("CleanAxisAlignedMesh: %d -> %d quads (%d planes, %d raw)"), NumQuads, Vertices.Num() / 4, Groups.Num(), RawQuads.Num());
}
