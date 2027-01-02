#include "LiminalSpaceRoomGenerator.h"
#include "LiminalSpace.h"
#include "Dom/JsonObject.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "Serialization/JsonReader.h"
#include "Serialization/JsonSerializer.h"

namespace
{
	struct FOpenEntry
	{
		int32 Floor = 0;
		int32 Axis = 0;
		int32 Plane = 0;
		int32 Pos = 0;
	};

	struct FDoorEntry
	{
		int32 Floor = 0;
		int32 Wall = 0;
		int32 Pos = 0;
	};

	struct FSGEdge
	{
		int32 A = 0;
		int32 B = 0;
		int32 Axis = 0;
		int32 Plane = 0;
		int32 Pos = 0;
	};

	FORCEINLINE bool ContainsInt(const TArray<int32>& Arr, int32 Value)
	{
		return Arr.Contains(Value);
	}

	FORCEINLINE int32 RandInt(int32 Min, int32 Max)
	{
		if (Max <= Min)
		{
			return Min;
		}
		return FMath::RandRange(Min, Max);
	}

	FString FormatMeters(int32 Cm)
	{
		// compact decimal like the Blueprint Conv_DoubleToString output (e.g. 6.6, 10, 8.1)
		double Value = static_cast<double>(Cm) / 100.0;
		FString Str = FString::Printf(TEXT("%.6g"), Value);
		return Str;
	}

	FString EscapeThemeJson(const FString& In)
	{
		return In.Replace(TEXT("\\"), TEXT("\\\\")).Replace(TEXT("\""), TEXT("\\\""));
	}

	// Theme grouping data (Content/Data/Themes/*.json, one theme per file): every theme has lists of asset references:
	//   ceilings / walls / floors  -> { "id": "...", "material": "/Game/.../MI_Asset.MI_Asset" }
	//   furniture / lights         -> { "id": "...", "actor": "/Game/.../BP_Actor.BP_Actor_C" }
	// The same asset may appear in several lists/themes. For now the generator only consumes the surface materials.
	FString PickRandomThemeMaterial(const TSharedPtr<FJsonObject>& ThemeObj, const TCHAR* ListName)
	{
		if (!ThemeObj.IsValid())
		{
			return FString();
		}
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!ThemeObj->TryGetArrayField(ListName, Arr) || !Arr || Arr->Num() == 0)
		{
			return FString();
		}
		TArray<FString> Materials;
		for (const TSharedPtr<FJsonValue>& Val : *Arr)
		{
			if (!Val.IsValid())
			{
				continue;
			}
			if (Val->Type == EJson::String)
			{
				const FString Mat = Val->AsString();
				if (!Mat.IsEmpty())
				{
					Materials.Add(Mat);
				}
			}
			else if (Val->Type == EJson::Object)
			{
				const TSharedPtr<FJsonObject> Entry = Val->AsObject();
				if (!Entry.IsValid())
				{
					continue;
				}
				FString Mat;
				if (Entry->TryGetStringField(TEXT("material"), Mat) && !Mat.IsEmpty())
				{
					Materials.Add(Mat);
				}
				else if (Entry->TryGetStringField(TEXT("asset"), Mat) && !Mat.IsEmpty())
				{
					Materials.Add(Mat);
				}
			}
		}
		if (Materials.Num() == 0)
		{
			return FString();
		}
		return Materials[FMath::RandRange(0, Materials.Num() - 1)];
	}

	void PickThemeActorList(const TSharedPtr<FJsonObject>& ThemeObj, const TCHAR* ListName, TArray<FString>& OutActors)
	{
		OutActors.Reset();
		if (!ThemeObj.IsValid())
		{
			return;
		}
		const TArray<TSharedPtr<FJsonValue>>* Arr = nullptr;
		if (!ThemeObj->TryGetArrayField(ListName, Arr) || !Arr)
		{
			return;
		}
		for (const TSharedPtr<FJsonValue>& Val : *Arr)
		{
			if (!Val.IsValid())
			{
				continue;
			}
			if (Val->Type == EJson::String)
			{
				const FString Path = Val->AsString();
				if (!Path.IsEmpty())
				{
					OutActors.Add(Path);
				}
			}
			else if (Val->Type == EJson::Object)
			{
				const TSharedPtr<FJsonObject> Entry = Val->AsObject();
				if (!Entry.IsValid())
				{
					continue;
				}
				FString Path;
				if ((Entry->TryGetStringField(TEXT("actor"), Path) || Entry->TryGetStringField(TEXT("class"), Path) || Entry->TryGetStringField(TEXT("blueprint"), Path)) && !Path.IsEmpty())
				{
					OutActors.Add(Path);
				}
			}
		}
	}

	struct FThemeSelection
	{
		FString CeilingMaterial;
		FString WallMaterial;
		FString FloorMaterial;
		TArray<FString> FurnitureActors;
		TArray<FString> LightActors;
	};

	struct FThemeLightPlacement
	{
		FString ActorClass;
		double X = 0.0;
		double Y = 0.0;
		double Z = 0.0;
	};

	struct FThemeFurniturePlacement
	{
		FString ActorClass;
		double X = 0.0;
		double Y = 0.0;
		double Z = 0.0;
		double Yaw = 0.0;
	};

	FThemeSelection ThemeSelectionFromObject(const TSharedPtr<FJsonObject>& ThemeObj)
	{
		FThemeSelection Sel;
		Sel.CeilingMaterial = PickRandomThemeMaterial(ThemeObj, TEXT("ceilings"));
		Sel.WallMaterial = PickRandomThemeMaterial(ThemeObj, TEXT("walls"));
		Sel.FloorMaterial = PickRandomThemeMaterial(ThemeObj, TEXT("floors"));
		PickThemeActorList(ThemeObj, TEXT("furniture"), Sel.FurnitureActors);
		PickThemeActorList(ThemeObj, TEXT("lights"), Sel.LightActors);
		return Sel;
	}

	// Themes live in Content/Data/Themes/*.json - one file per theme, e.g. Office.json:
	//   { "version": 3, "id": "office", "title": "Офис",
	//     "ceilings": [...], "walls": [...], "floors": [...], "furniture": [...], "lights": [...] }
	// Lookup is case-insensitive and matches the theme id, title, file name (without extension) or legacy key.
	// Files in the legacy multi-theme format { "themes": { "<key>": { ... } } } are also accepted, and the old
	// Content/Data/Themes.json is used as a fallback when the theme was not found in the Themes directory.
	FThemeSelection LoadThemeSelection(const FString& Theme)
	{
		FThemeSelection Sel;
		const FString Key = Theme.IsEmpty() ? TEXT("office") : Theme;
		const FString ThemesDir = FPaths::ProjectContentDir() / TEXT("Data/Themes");
		bool bFound = false;

		auto MatchesKey = [&Key](const FString& Candidate)
		{
			return !Candidate.IsEmpty() && Candidate.Equals(Key, ESearchCase::IgnoreCase);
		};

		auto TryThemeObject = [&](const TSharedPtr<FJsonObject>& Obj, const FString& CandidateKey, const FString& FileTitle, const FString& SourcePath, const TCHAR* SourceKind) -> bool
		{
			if (!Obj.IsValid())
			{
				return false;
			}
			FString Id;
			FString Title;
			Obj->TryGetStringField(TEXT("id"), Id);
			Obj->TryGetStringField(TEXT("title"), Title);
			if (!MatchesKey(CandidateKey) && !MatchesKey(Id) && !MatchesKey(Title) && !MatchesKey(FileTitle))
			{
				return false;
			}
			Sel = ThemeSelectionFromObject(Obj);
			bFound = true;
			UE_LOG(LogLiminalSpace, Log, TEXT("Themes: '%s' matched (%s) in %s -> wall=%s ceiling=%s floor=%s furniture=%d lights=%d"),
				*Key, SourceKind, *SourcePath, *Sel.WallMaterial, *Sel.CeilingMaterial, *Sel.FloorMaterial, Sel.FurnitureActors.Num(), Sel.LightActors.Num());
			return true;
		};

		// 1) One-theme-per-file directory Content/Data/Themes/*.json.
		TArray<FString> FileNames;
		IFileManager::Get().FindFiles(FileNames, *(ThemesDir / TEXT("*.json")), true, false);
		FileNames.Sort();
		for (const FString& FileName : FileNames)
		{
			const FString FilePath = ThemesDir / FileName;
			const FString FileTitle = FPaths::GetBaseFilename(FileName);
			FString JsonText;
			if (!FFileHelper::LoadFileToString(JsonText, *FilePath))
			{
				UE_LOG(LogLiminalSpace, Warning, TEXT("Themes: cannot read %s"), *FilePath);
				continue;
			}
			TSharedPtr<FJsonObject> Root;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(JsonText);
			if (!FJsonSerializer::Deserialize(Reader, Root) || !Root.IsValid())
			{
				UE_LOG(LogLiminalSpace, Warning, TEXT("Themes: invalid JSON in %s"), *FilePath);
				continue;
			}
			const TSharedPtr<FJsonObject>* ThemesPtr = nullptr;
			if (Root->TryGetObjectField(TEXT("themes"), ThemesPtr) && ThemesPtr && ThemesPtr->IsValid())
			{
				for (const auto& Pair : (*ThemesPtr)->Values)
				{
					const TSharedPtr<FJsonObject>* ObjPtr = nullptr;
					if (Pair.Value.IsValid() && Pair.Value->TryGetObject(ObjPtr) && ObjPtr && ObjPtr->IsValid())
					{
						if (TryThemeObject(*ObjPtr, FString(Pair.Key), FileTitle, FilePath, TEXT("legacy multi-theme file")))
						{
							break;
						}
					}
				}
			}
			else if (TryThemeObject(Root, FileTitle, FileTitle, FilePath, TEXT("single-theme file")))
			{
				// matched
			}
			if (bFound)
			{
				return Sel;
			}
		}

		// 2) Fallback: legacy all-in-one Content/Data/Themes.json.
		const FString LegacyPath = FPaths::ProjectContentDir() / TEXT("Data/Themes.json");
		FString LegacyText;
		if (FFileHelper::LoadFileToString(LegacyText, *LegacyPath))
		{
			TSharedPtr<FJsonObject> Root;
			const TSharedRef<TJsonReader<>> Reader = TJsonReaderFactory<>::Create(LegacyText);
			if (FJsonSerializer::Deserialize(Reader, Root) && Root.IsValid())
			{
				const TSharedPtr<FJsonObject>* ThemesPtr = nullptr;
				if (Root->TryGetObjectField(TEXT("themes"), ThemesPtr) && ThemesPtr && ThemesPtr->IsValid())
				{
					for (const auto& Pair : (*ThemesPtr)->Values)
					{
						const TSharedPtr<FJsonObject>* ObjPtr = nullptr;
						if (Pair.Value.IsValid() && Pair.Value->TryGetObject(ObjPtr) && ObjPtr && ObjPtr->IsValid())
						{
							if (TryThemeObject(*ObjPtr, FString(Pair.Key), FString(), LegacyPath, TEXT("legacy Themes.json")))
							{
								return Sel;
							}
						}
					}
				}
			}
		}

		UE_LOG(LogLiminalSpace, Warning, TEXT("Themes: theme '%s' not found in %s (and no legacy match in %s)"), *Key, *ThemesDir, *LegacyPath);
		return Sel;
	}
}

FString ULiminalSpaceRoomGenerator::GenerateLocalBuildingJson(double WidthM, double DepthM, double HeightM, int32 DoorCount, double WorldGridSize)
{
	return GenerateLocalBuildingJsonForTheme(WidthM, DepthM, HeightM, DoorCount, WorldGridSize, TEXT("office"));
}

FString ULiminalSpaceRoomGenerator::GenerateLocalBuildingJsonForTheme(double WidthM, double DepthM, double HeightM, int32 DoorCount, double WorldGridSize, const FString& Theme)
{
	// ================= input validation: max world grid cell, 0.3 m steps =================
	const int32 MaxCells = FMath::RoundToInt(WorldGridSize / 0.3);
	const int32 WC = FMath::Min(FMath::RoundToInt(WidthM / 0.3), MaxCells);
	const int32 DC = FMath::Min(FMath::RoundToInt(DepthM / 0.3), MaxCells);
	const int32 HC = FMath::Min(FMath::RoundToInt(HeightM / 0.3), MaxCells);
	const int32 W = WC * 30;
	const int32 D = DC * 30;
	const int32 H = HC * 30;

	// ================= floors: per-floor recursive ceiling heights =================
	// Remaining height starts at the quantized total H (cm):
	//   remaining <= 2.5 m : first floor gets a 3 m ceiling and stops; on later floors stop without creating a floor
	//   remaining <= 5 m   : ceiling = remaining (top floor) and stop
	//   remaining > 5 m    : random ceiling 2.5..3.5 m, subtract occupied height (ceiling + 10 cm slab), repeat
	TArray<double> FloorBaseZ;
	TArray<double> FloorCeilZ;
	{
		double RemainingCm = static_cast<double>(H);
		double BaseZ = 0.0;
		const int32 MaxFloors = 16;
		while (FloorBaseZ.Num() < MaxFloors)
		{
			double CeilHeightCm = 0.0;
			bool bFinal = false;
			if (RemainingCm <= 250.0)
			{
				if (FloorBaseZ.Num() == 0)
				{
					CeilHeightCm = 300.0;
					bFinal = true;
				}
				else
				{
					break;
				}
			}
			else if (RemainingCm <= 500.0)
			{
				CeilHeightCm = RemainingCm;
				bFinal = true;
			}
			else
			{
				CeilHeightCm = static_cast<double>(RandInt(250, 350));
			}
			FloorBaseZ.Add(BaseZ);
			FloorCeilZ.Add(BaseZ + CeilHeightCm);
			if (bFinal)
			{
				break;
			}
			BaseZ += CeilHeightCm + 10.0;
			RemainingCm -= (CeilHeightCm + 10.0);
		}
	}
	const int32 NF = FloorBaseZ.Num();
	const double TotalHeightCm = (FloorCeilZ.Num() > 0) ? FloorCeilZ.Last() : static_cast<double>(H);
	const bool bCompound = (W > 500) || (D > 500) || (H > 500);

	// ================= growth grid (3..8 cells per axis) =================
	const int32 NX = FMath::Clamp(FMath::RoundToInt(static_cast<double>(D) / 120.0), 3, 8);
	const int32 NY = FMath::Clamp(FMath::RoundToInt(static_cast<double>(W) / 120.0), 3, 8);
	const int32 Area = NX * NY;
	const double CellX = static_cast<double>(D) / static_cast<double>(NX);
	const double CellY = static_cast<double>(W) / static_cast<double>(NY);

	// ================= stair block: 4 columns (3 columns when NX == 3), two adjacent rows shifted from the entrance =================
	// 4 columns (NX >= 4): 2 central flight columns with a full free landing cell on both ends (top and bottom);
	// 3 columns (NX == 3): flight length 2*cellX - 80, free landing cell (cellX) on the bottom end and 80 cm at the top end.
	const int32 StairCols = (NX >= 4) ? 4 : 3;
	const int32 SRunI = NX - StairCols;
	int32 SRunJ = 0;
	int32 SRunJ2 = 0;
	int32 GuardRow = -1;
	if ((NY % 2) == 0)
	{
		SRunJ = NY / 2 - 2;
		SRunJ2 = NY / 2 - 1;
		GuardRow = NY / 2;
	}
	else
	{
		SRunJ = (NY / 2) - 1;
		SRunJ2 = SRunJ + 1;
		GuardRow = SRunJ2 + 1;
	}
	if (GuardRow < 0 || GuardRow >= NY)
	{
		GuardRow = -1;
	}

	// stair-room seed cells (StairCols x 2 block + entrance guard cell in the last column)
	TArray<int32> StairCells;
	StairCells.Reserve(10);
	for (int32 si = 0; si < StairCols; ++si)
	{
		StairCells.Add((SRunI + si) + SRunJ * NX);
		StairCells.Add((SRunI + si) + SRunJ2 * NX);
	}
	if (GuardRow >= 0)
	{
		const int32 GuardIdx = (NX - 1) + GuardRow * NX;
		if (!StairCells.Contains(GuardIdx))
		{
			StairCells.Add(GuardIdx);
		}
	}

	// flights: even flights in row j [SX, SX+len] ascending +X; odd flights in row j2 [SX2, SX2+len] ascending -X.
	// Both flights have a free landing at the top AND at the bottom (a full cell on both ends when NX >= 4).
	// Long sides must touch a wall with the whole side or not touch at all:
	//  - row j outer (low-Y) side: exterior wall face for j == 0, otherwise the inner face of the 20 cm internal wall
	//    (wall spans [boundary-10, boundary+10]); the flight is snapped into the wall face by <= 1 cm (full contact);
	//  - row j2 outer (high-Y) side: inner face of the 20 cm internal wall at the row j2 / j2+1 boundary, snapped the same way;
	//    the odd flight footprint never reaches the last (guard) column where that wall is absent.
	// The opposite long side of each flight faces the companion stair row (same room, no wall) - a clear gap, no partial touch.
	const double BlockStart = -static_cast<double>(D) * 0.5 + static_cast<double>(SRunI) * CellX;
	int32 SX = 0;
	int32 SX2 = 0;
	int32 SXLen = 0;
	if (NX >= 4)
	{
		const double XA = -static_cast<double>(D) * 0.5 + static_cast<double>(NX - 3) * CellX; // start of col NX-3
		const double XB = -static_cast<double>(D) * 0.5 + static_cast<double>(NX - 1) * CellX; // start of col NX-1
		SX = FMath::CeilToInt(XA);
		SXLen = FMath::FloorToInt(XB) - SX;
		SX2 = SX;
	}
	else
	{
		// NX == 3: even [col1 start, D/2-80], odd [-D/2+80, D/2-cellX], both length 2*cellX-80
		SX = FMath::RoundToInt(-static_cast<double>(D) * 0.5 + CellX);
		SX2 = FMath::CeilToInt(-static_cast<double>(D) * 0.5 + 80.0);
		SXLen = FMath::FloorToInt(static_cast<double>(D) * 0.5 - CellX - static_cast<double>(SX2));
	}
	const double BoundaryLow = -static_cast<double>(W) * 0.5 + static_cast<double>(SRunJ) * CellY;
	const int32 StairY = (SRunJ == 0) ? (-(W / 2)) : FMath::FloorToInt(BoundaryLow + 10.0);
	const double BoundaryHigh = -static_cast<double>(W) * 0.5 + static_cast<double>(SRunJ2 + 1) * CellY;
	const int32 StairY2 = FMath::CeilToInt(BoundaryHigh - 10.0 - 80.0);
	const double ZoneX0 = BlockStart - 25.0;
	const double ZoneX1 = static_cast<double>(D) * 0.5 + 25.0;
	const double ZoneY0 = static_cast<double>(FMath::Min(StairY, StairY2)) - 25.0;
	const double ZoneY1 = static_cast<double>(FMath::Max(StairY, StairY2)) + 105.0;

	// The stair room never grows on multi-room floors: it keeps exactly the stair block + guard cell, so every
	// wall along the flights stays continuous. Together with the flush flight Y placement above, each staircase
	// side either touches a full wall along its whole length or faces the open companion stair row / room.

	// ================= global state =================
	TArray<int32> Owner;
	Owner.Init(-1, NF * Area);
	TArray<int32> VertIds;
	TArray<FOpenEntry> Opens;
	TArray<FDoorEntry> Doors;
	TArray<FString> Maps;
	TArray<int32> RoomCounts;
	TArray<int32> FloorStairRoom;
	Maps.Reserve(NF);
	RoomCounts.Reserve(NF);
	FloorStairRoom.Reserve(NF);

	int32 NextId = 0;
	const int32 DoorN = FMath::Clamp(DoorCount, 2, 8);
	const int32 DoorBase = RandInt(0, NF - 1);

	// ================= per-floor partition =================
	for (int32 f = 0; f < NF; ++f)
	{
		const int32 Base = f * Area;

		// count vertical rooms already occupying cells on this floor
		TSet<int32> PresentVert;
		for (int32 pc = 0; pc < Area; ++pc)
		{
			const int32 Own = Owner[Base + pc];
			if (Own >= 0)
			{
				PresentVert.Add(Own);
			}
		}
		const int32 VPresent = PresentVert.Num();

		// target room count on this floor (including stair room and present vertical rooms)
		int32 KF = 1;
		if (bCompound)
		{
			const int32 KMax = Area / 25;
			KF = 2 + RandInt(0, KMax - 2);
		}
		int32 NewSeeds = KF - 1 - VPresent;
		if (KF > 1 && NewSeeds < 1)
		{
			// multi-room floors always get a normal growable room besides the stair room
			NewSeeds = 1;
		}
		if (NewSeeds < 0)
		{
			NewSeeds = 0;
		}

		// stair room of this floor
		const int32 GStair = NextId++;
		for (const int32 SC : StairCells)
		{
			Owner[Base + SC] = GStair;
		}
		TArray<int32> Active;
		Active.Add(GStair);

		// rare vertical seed spanning 2 (rarely 3) floors with the same 2-cell footprint on all its floors
		if (bCompound && NF > 1 && f < NF - 1 && NewSeeds > 0)
		{
			if (VertIds.Num() < 2 && RandInt(0, 3) == 0)
			{
				int32 VLen = 2;
				if (f + 2 < NF && RandInt(0, 3) == 0)
				{
					VLen = 3;
				}
				bool bVOk = false;
				for (int32 vt = 0; vt < 60 && !bVOk; ++vt)
				{
					// only one vertical room per building (mirrors the Blueprint check on the vertical list)
					if (VertIds.Num() != 0)
					{
						break;
					}
					int32 Ci, Cj, Ci2, Cj2;
					const int32 Orient = RandInt(0, 1);
					if (Orient == 0)
					{
						Ci = RandInt(0, NX - 2);
						Cj = RandInt(0, NY - 1);
						Ci2 = Ci + 1;
						Cj2 = Cj;
					}
					else
					{
						Ci = RandInt(0, NX - 1);
						Cj = RandInt(0, NY - 2);
						Ci2 = Ci;
						Cj2 = Cj + 1;
					}
					const int32 C1 = Ci + Cj * NX;
					const int32 C2 = Ci2 + Cj2 * NX;
					bool bCellFree = !StairCells.Contains(C1) && !StairCells.Contains(C2);
					if (bCellFree)
					{
						for (int32 vf = 0; vf < VLen; ++vf)
						{
							const int32 FBase = (f + vf) * Area;
							if (Owner[FBase + C1] != -1 || Owner[FBase + C2] != -1)
							{
								bCellFree = false;
								break;
							}
						}
					}
					if (bCellFree)
					{
						const int32 Gv = NextId++;
						for (int32 asf = 0; asf < VLen; ++asf)
						{
							const int32 FBase = (f + asf) * Area;
							Owner[FBase + C1] = Gv;
							Owner[FBase + C2] = Gv;
						}
						VertIds.Add(Gv);
						bVOk = true;
						--NewSeeds;
					}
				}
			}
		}

		// normal seeds
		if (KF > 1 && NewSeeds < 1)
		{
			NewSeeds = 1;
		}
		for (int32 gs = 0; gs < NewSeeds; ++gs)
		{
			for (int32 gt = 0; gt < 200; ++gt)
			{
				const int32 Idx = RandInt(0, Area - 1);
				if (Owner[Base + Idx] == -1)
				{
					const int32 RoomId = NextId++;
					Owner[Base + Idx] = RoomId;
					Active.Add(RoomId);
					break;
				}
			}
		}

		// count assigned cells on this floor
		int32 Assigned = 0;
		for (int32 ac = 0; ac < Area; ++ac)
		{
			if (Owner[Base + ac] >= 0)
			{
				++Assigned;
			}
		}

		// round-robin growth on this floor
		for (int32 gr = 0; gr < Area + 2 && Assigned < Area; ++gr)
		{
			for (int32 gk = 0; gk < Active.Num() && Assigned < Area; ++gk)
			{
				const int32 RoomId = Active[gk];
				// the stair room keeps only its fixed block + guard cells so walls along the flights stay continuous
				if (RoomId == GStair && Active.Num() > 1)
				{
					continue;
				}
				TArray<int32> Cand;
				for (int32 gc = 0; gc < Area; ++gc)
				{
					if (Owner[Base + gc] != RoomId)
					{
						continue;
					}
					const int32 Gi = gc % NX;
					const int32 Gj = gc / NX;
					auto TryAddCandidate = [&](int32 Neighbor)
					{
						if (Owner[Base + Neighbor] == -1 && !Cand.Contains(Neighbor))
						{
							Cand.Add(Neighbor);
						}
					};
					if (Gi > 0) { TryAddCandidate(gc - 1); }
					if (Gi < NX - 1) { TryAddCandidate(gc + 1); }
					if (Gj > 0) { TryAddCandidate(gc - NX); }
					if (Gj < NY - 1) { TryAddCandidate(gc + NX); }
				}
				if (Cand.Num() > 0)
				{
					const int32 Chosen = Cand[RandInt(0, Cand.Num() - 1)];
					Owner[Base + Chosen] = RoomId;
					++Assigned;
				}
			}
		}

		// fallback flood-fill of any leftover cell through active (non-vertical) neighbours
		for (int32 fill = 0; fill < 2 * Area; ++fill)
		{
			for (int32 fc = 0; fc < Area; ++fc)
			{
				if (Owner[Base + fc] != -1)
				{
					continue;
				}
				const int32 Fi = fc % NX;
				const int32 Fj = fc / NX;
				int32 Ft = -1;
				auto TryTake = [&](int32 Neighbor)
				{
					if (Ft != -1)
					{
						return;
					}
					const int32 NOwn = Owner[Base + Neighbor];
					if (NOwn >= 0 && !VertIds.Contains(NOwn) && !(Active.Num() > 1 && NOwn == GStair))
					{
						Ft = NOwn;
					}
				};
				if (Fi > 0) { TryTake(fc - 1); }
				if (Fi < NX - 1) { TryTake(fc + 1); }
				if (Fj > 0) { TryTake(fc - NX); }
				if (Fj < NY - 1) { TryTake(fc + NX); }
				if (Ft >= 0)
				{
					Owner[Base + fc] = Ft;
				}
			}
		}

		// remaining free pockets become separate connected normal rooms (never the stair room, so protected walls stay)
		for (int32 fc2 = 0; fc2 < Area; ++fc2)
		{
			if (Owner[Base + fc2] != -1)
			{
				continue;
			}
			const int32 GNewRoom = NextId++;
			TArray<int32> Queue;
			Queue.Add(fc2);
			Owner[Base + fc2] = GNewRoom;
			for (int32 qi = 0; qi < Queue.Num(); ++qi)
			{
				const int32 QC = Queue[qi];
				const int32 Qi = QC % NX;
				const int32 Qj = QC / NX;
				auto PushCell = [&](int32 Neighbor)
				{
					if (Owner[Base + Neighbor] == -1)
					{
						Owner[Base + Neighbor] = GNewRoom;
						Queue.Add(Neighbor);
					}
				};
				if (Qi > 0) { PushCell(QC - 1); }
				if (Qi < NX - 1) { PushCell(QC + 1); }
				if (Qj > 0) { PushCell(QC - NX); }
				if (Qj < NY - 1) { PushCell(QC + NX); }
			}
			Active.Add(GNewRoom);
		}

		// merge small active rooms (<6 cells) into an adjacent non-vertical room
		for (int32 ai = 0; ai < Active.Num(); ++ai)
		{
			const int32 RoomId = Active[ai];
			int32 Small = 0;
			for (int32 mc = 0; mc < Area; ++mc)
			{
				if (Owner[Base + mc] == RoomId)
				{
					++Small;
				}
			}
			if (Small <= 0 || Small >= 6)
			{
				continue;
			}
			int32 Adj = -1;
			for (int32 mcell = 0; mcell < Area && Adj == -1; ++mcell)
			{
				if (Owner[Base + mcell] != RoomId)
				{
					continue;
				}
				const int32 Mi = mcell % NX;
				const int32 Mj = mcell / NX;
				auto TryNeighbor = [&](int32 Neighbor)
				{
					if (Adj != -1)
					{
						return;
					}
					const int32 Mv = Owner[Base + Neighbor];
					if (Mv >= 0 && Mv != RoomId && !VertIds.Contains(Mv) && !(Active.Num() > 1 && Mv == GStair))
					{
						Adj = Mv;
					}
				};
				if (Mi > 0) { TryNeighbor(mcell - 1); }
				if (Mi < NX - 1) { TryNeighbor(mcell + 1); }
				if (Mj > 0) { TryNeighbor(mcell - NX); }
				if (Mj < NY - 1) { TryNeighbor(mcell + NX); }
			}
			if (Adj >= 0)
			{
				for (int32 mset = 0; mset < Area; ++mset)
				{
					if (Owner[Base + mset] == RoomId)
					{
						Owner[Base + mset] = Adj;
					}
				}
			}
		}

		// remap this floor's owners to local 0..K-1
		TMap<int32, int32> Remap;
		int32 KNew = 0;
		for (int32 rc = 0; rc < Area; ++rc)
		{
			int32 Old = Owner[Base + rc];
			if (Old < 0)
			{
				Old = 0;
			}
			int32* Found = Remap.Find(Old);
			if (!Found)
			{
				const int32 NewIdx = KNew++;
				Remap.Add(Old, NewIdx);
				Owner[Base + rc] = NewIdx;
			}
			else
			{
				Owner[Base + rc] = *Found;
			}
		}
		{
			int32 LocalStairRoom = 0;
			if (const int32* FoundStair = Remap.Find(GStair))
			{
				LocalStairRoom = *FoundStair;
			}
			FloorStairRoom.Add(LocalStairRoom);
		}

		// ============ doors on this floor (facade position must be clear of internal walls) ============
		for (int32 d = 0; d < DoorN; ++d)
		{
			if (((DoorBase + d) % NF) != f)
			{
				continue;
			}
			bool bPlaced = false;
			for (int32 dt = 0; dt < 160 && !bPlaced; ++dt)
			{
				const int32 TW = RandInt(0, 3);
				const int32 Half = (TW < 2) ? (W / 2) : (D / 2);
				const int32 TPos = RandInt(50 - Half, Half - 50);
				bool bValid = true;
				if (TW == 0 && f == 0 && FMath::Abs(TPos) < 95)
				{
					bValid = false;
				}
				for (const FDoorEntry& Existing : Doors)
				{
					if (Existing.Floor == f && Existing.Wall == TW && FMath::Abs(TPos - Existing.Pos) < 95)
					{
						bValid = false;
					}
				}
				// keep away from stairs (north/south pos is Y, east/west pos is X)
				const double TPosD = static_cast<double>(TPos);
				if (TW == 0)
				{
					if (ZoneX1 > static_cast<double>(D) * 0.5 - 25.0 && TPosD > ZoneY0 - 35.0 && TPosD < ZoneY1 + 35.0)
					{
						bValid = false;
					}
				}
				else if (TW == 1)
				{
					if (ZoneX0 < -static_cast<double>(D) * 0.5 + 25.0 && TPosD > ZoneY0 - 35.0 && TPosD < ZoneY1 + 35.0)
					{
						bValid = false;
					}
				}
				else if (TW == 2)
				{
					if (ZoneY1 > static_cast<double>(W) * 0.5 - 25.0 && TPosD > ZoneX0 - 35.0 && TPosD < ZoneX1 + 35.0)
					{
						bValid = false;
					}
				}
				else
				{
					if (ZoneY0 < -static_cast<double>(W) * 0.5 + 25.0 && TPosD > ZoneX0 - 35.0 && TPosD < ZoneX1 + 35.0)
					{
						bValid = false;
					}
				}
				// internal walls meeting this facade must not overlap the 90 cm door opening (wall is 20 cm thick)
				if (bValid)
				{
					if (TW < 2)
					{
						const int32 Col = (TW == 0) ? (NX - 1) : 0;
						for (int32 bd = 0; bd < NY - 1 && bValid; ++bd)
						{
							const int32 RoomA = Owner[Base + Col + bd * NX];
							const int32 RoomB = Owner[Base + Col + (bd + 1) * NX];
							if (RoomA != RoomB)
							{
								const double Bound = -static_cast<double>(W) * 0.5 + static_cast<double>(bd + 1) * CellY;
								if (FMath::Abs(TPosD - Bound) < 58.0)
								{
									bValid = false;
								}
							}
						}
					}
					else
					{
						const int32 Row = (TW == 2) ? (NY - 1) : 0;
						for (int32 bd2 = 0; bd2 < NX - 1 && bValid; ++bd2)
						{
							const int32 RoomA = Owner[Base + bd2 + Row * NX];
							const int32 RoomB = Owner[Base + (bd2 + 1) + Row * NX];
							if (RoomA != RoomB)
							{
								const double Bound = -static_cast<double>(D) * 0.5 + static_cast<double>(bd2 + 1) * CellX;
								if (FMath::Abs(TPosD - Bound) < 58.0)
								{
									bValid = false;
								}
							}
						}
					}
				}
				if (bValid)
				{
					FDoorEntry Entry;
					Entry.Floor = f;
					Entry.Wall = TW;
					Entry.Pos = TPos;
					Doors.Add(Entry);
					bPlaced = true;
				}
			}
		}

		// ============ doorless openings on this floor: adjacency graph + spanning tree ============
		TArray<FSGEdge> Edges;
		// walls perpendicular to X (axis 0)
		for (int32 ej = 0; ej < NY; ++ej)
		{
			for (int32 ei = 0; ei < NX - 1; ++ei)
			{
				const int32 Eoa = Owner[Base + ei + ej * NX];
				const int32 Eob = Owner[Base + (ei + 1) + ej * NX];
				if (Eoa != Eob)
				{
					FSGEdge Edge;
					Edge.A = Eoa;
					Edge.B = Eob;
					Edge.Axis = 0;
					Edge.Plane = FMath::RoundToInt(-static_cast<double>(D) * 0.5 + static_cast<double>(ei + 1) * CellX);
					Edge.Pos = FMath::RoundToInt(-static_cast<double>(W) * 0.5 + (static_cast<double>(ej) + 0.5) * CellY);
					Edges.Add(Edge);
				}
			}
		}
		// walls perpendicular to Y (axis 1)
		for (int32 ej2 = 0; ej2 < NY - 1; ++ej2)
		{
			for (int32 ei2 = 0; ei2 < NX; ++ei2)
			{
				const int32 Eoa = Owner[Base + ei2 + ej2 * NX];
				const int32 Eob = Owner[Base + ei2 + (ej2 + 1) * NX];
				if (Eoa != Eob)
				{
					FSGEdge Edge;
					Edge.A = Eoa;
					Edge.B = Eob;
					Edge.Axis = 1;
					Edge.Plane = FMath::RoundToInt(-static_cast<double>(W) * 0.5 + static_cast<double>(ej2 + 1) * CellY);
					Edge.Pos = FMath::RoundToInt(-static_cast<double>(D) * 0.5 + (static_cast<double>(ei2) + 0.5) * CellX);
					Edges.Add(Edge);
				}
			}
		}

		TArray<bool> Visited;
		Visited.Init(false, 64);
		if (KNew > 0)
		{
			Visited[0] = true;
		}
		int32 Connected = 1;
		const int32 EdgesN = Edges.Num();
		for (int32 pass = 0; pass < KNew + 2; ++pass)
		{
			if (Connected >= KNew)
			{
				break;
			}
			for (int32 ed = 0; ed < EdgesN && Connected < KNew; ++ed)
			{
				const FSGEdge& Edge = Edges[ed];
				if (Visited[Edge.A] == Visited[Edge.B])
				{
					continue;
				}
				const double Px = (Edge.Axis == 0) ? static_cast<double>(Edge.Plane) : static_cast<double>(Edge.Pos);
				const double Py = (Edge.Axis == 0) ? static_cast<double>(Edge.Pos) : static_cast<double>(Edge.Plane);
				bool bBad = false;
				auto HitsStairRect = [&](bool bEven)
				{
					if (bEven)
					{
						return Px >= static_cast<double>(SX) - 45.0 && Px <= static_cast<double>(SX + SXLen) + 45.0
							&& Py >= static_cast<double>(StairY) - 45.0 && Py <= static_cast<double>(StairY) + 125.0;
					}
					return Px >= static_cast<double>(SX2) - 45.0 && Px <= static_cast<double>(SX2 + SXLen) + 45.0
						&& Py >= static_cast<double>(StairY2) - 45.0 && Py <= static_cast<double>(StairY2) + 125.0;
				};
				// current flight on this floor (exists below the top floor)
				if (f < NF - 1)
				{
					if (HitsStairRect((f % 2) == 0))
					{
						bBad = true;
					}
				}
				// hole of the previous flight (exists above the ground floor)
				if (f >= 1)
				{
					if (HitsStairRect(((f - 1) % 2) == 0))
					{
						bBad = true;
					}
				}
				if (!bBad)
				{
					FOpenEntry Open;
					Open.Floor = f;
					Open.Axis = Edge.Axis;
					Open.Plane = Edge.Plane;
					Open.Pos = Edge.Pos;
					Opens.Add(Open);
					Visited[Edge.A] = true;
					Visited[Edge.B] = true;
					++Connected;
				}
			}
		}

		// cellmap string of this floor
		FString MapStr;
		MapStr.Reserve(Area);
		for (int32 mc2 = 0; mc2 < Area; ++mc2)
		{
			int32 Own = Owner[Base + mc2];
			if (Own < 0) { Own = 0; }
			if (Own > 7) { Own = 7; }
			static const TCHAR Digits[] = TEXT("01234567");
			MapStr.AppendChar(Digits[Own]);
		}
		Maps.Add(MapStr);
		RoomCounts.Add(KNew);
	}

	// ================= JSON =================
	const int32 HallNumber = RandInt(100, 999);
	const int32 Pal = RandInt(0, 2);
	const TCHAR* FloorC = TEXT("#6A6F60");
	const TCHAR* CeilC = TEXT("#A4A894");
	const TCHAR* WallC = TEXT("#8D917A");
	if (Pal == 1)
	{
		FloorC = TEXT("#7A7A6E");
		CeilC = TEXT("#C9C4B4");
		WallC = TEXT("#B8B09A");
	}
	else if (Pal == 2)
	{
		FloorC = TEXT("#5F6A72");
		CeilC = TEXT("#B8C2C8");
		WallC = TEXT("#8F9AA0");
	}

	// theme selection (Content/Data/Themes.json); empty lists keep the palette color/roughness fallback
	const FThemeSelection ThemeSel = LoadThemeSelection(Theme);

	// theme lights: x1.5 of the original 1..4 per room per floor (base Clamp(Ceil(Cells/3),1,4) * 1.5, rounded -> 2..6),
	// spread across the room cells by farthest-point sampling from the room centroid, mounted at the floor ceiling
	TArray<FThemeLightPlacement> LightPlacements;
	// Pre-scaling light slots (old formula) used as the furniture target basis so furniture density is unchanged
	int32 BaseLightSlots = 0;
	if (ThemeSel.LightActors.Num() > 0)
	{
		for (int32 f = 0; f < NF; ++f)
		{
			const int32 Base = f * Area;
			const int32 K = (f < RoomCounts.Num()) ? RoomCounts[f] : 0;
			const double CeilZ = FloorCeilZ[f] - 1.0;
			// stairwell opening in the slab above this floor (flight f of the staircase);
			// ceiling lights must not overlap this opening (fixture half-size 30 cm + 5 cm clearance)
			const bool bHasHoleAbove = (f < NF - 1);
			double HoleX0 = 0.0, HoleX1 = 0.0, HoleY0 = 0.0, HoleY1 = 0.0;
			if (bHasHoleAbove)
			{
				if ((f % 2) == 0)
				{
					HoleX0 = SX;
					HoleX1 = SX + SXLen;
					HoleY0 = StairY;
					HoleY1 = StairY + 80.0;
				}
				else
				{
					HoleX0 = SX2;
					HoleX1 = SX2 + SXLen;
					HoleY0 = StairY2;
					HoleY1 = StairY2 + 80.0;
				}
			}
			const double LightHalf = 35.0;
			for (int32 r = 0; r < K; ++r)
			{
				TArray<int32> Cells;
				for (int32 c = 0; c < Area; ++c)
				{
					if (Owner[Base + c] != r)
					{
						continue;
					}
					if (bHasHoleAbove)
					{
						const double CX = -static_cast<double>(D) * 0.5 + (static_cast<double>(c % NX) + 0.5) * CellX;
						const double CY = -static_cast<double>(W) * 0.5 + (static_cast<double>(c / NX) + 0.5) * CellY;
						const bool bOverlapsHole = (CX + LightHalf > HoleX0) && (CX - LightHalf < HoleX1)
							&& (CY + LightHalf > HoleY0) && (CY - LightHalf < HoleY1);
						if (bOverlapsHole)
						{
							continue;
						}
					}
					Cells.Add(c);
				}
				if (Cells.Num() == 0)
				{
					continue;
				}
				double AvgX = 0.0, AvgY = 0.0;
				for (int32 c : Cells)
				{
					AvgX += -static_cast<double>(D) * 0.5 + (static_cast<double>(c % NX) + 0.5) * CellX;
					AvgY += -static_cast<double>(W) * 0.5 + (static_cast<double>(c / NX) + 0.5) * CellY;
				}
				AvgX /= static_cast<double>(Cells.Num());
				AvgY /= static_cast<double>(Cells.Num());

				const int32 BaseLights = FMath::Clamp(FMath::CeilToInt(static_cast<double>(Cells.Num()) / 3.0), 1, 4);
				BaseLightSlots += BaseLights;
				// 1.5x light count: 1->2, 2->3, 3->5, 4->6 (cells limit and the 192 cap still apply)
				const int32 NumLights = FMath::Clamp(FMath::RoundToInt(static_cast<double>(BaseLights) * 1.5), 1, 6);
				TArray<int32> Chosen;
				int32 First = Cells[0];
				double FirstDist = TNumericLimits<double>::Max();
				for (int32 c : Cells)
				{
					const double CX = -static_cast<double>(D) * 0.5 + (static_cast<double>(c % NX) + 0.5) * CellX;
					const double CY = -static_cast<double>(W) * 0.5 + (static_cast<double>(c / NX) + 0.5) * CellY;
					const double Dist = FMath::Square(CX - AvgX) + FMath::Square(CY - AvgY);
					if (Dist < FirstDist)
					{
						FirstDist = Dist;
						First = c;
					}
				}
				Chosen.Add(First);
				while (Chosen.Num() < NumLights && Chosen.Num() < Cells.Num())
				{
					int32 BestCell = -1;
					double BestMinDist = -1.0;
					for (int32 c : Cells)
					{
						if (Chosen.Contains(c))
						{
							continue;
						}
						const double CX = -static_cast<double>(D) * 0.5 + (static_cast<double>(c % NX) + 0.5) * CellX;
						const double CY = -static_cast<double>(W) * 0.5 + (static_cast<double>(c / NX) + 0.5) * CellY;
						double MinDist = TNumericLimits<double>::Max();
						for (int32 sel : Chosen)
						{
							const double SXc = -static_cast<double>(D) * 0.5 + (static_cast<double>(sel % NX) + 0.5) * CellX;
							const double SYc = -static_cast<double>(W) * 0.5 + (static_cast<double>(sel / NX) + 0.5) * CellY;
							MinDist = FMath::Min(MinDist, FMath::Square(CX - SXc) + FMath::Square(CY - SYc));
						}
						if (MinDist > BestMinDist)
						{
							BestMinDist = MinDist;
							BestCell = c;
						}
					}
					if (BestCell < 0)
					{
						break;
					}
					Chosen.Add(BestCell);
				}
				for (int32 c : Chosen)
				{
					if (LightPlacements.Num() >= 192)
					{
						break;
					}
					FThemeLightPlacement LP;
					LP.ActorClass = ThemeSel.LightActors[FMath::RandRange(0, ThemeSel.LightActors.Num() - 1)];
					LP.X = -static_cast<double>(D) * 0.5 + (static_cast<double>(c % NX) + 0.5) * CellX;
					LP.Y = -static_cast<double>(W) * 0.5 + (static_cast<double>(c / NX) + 0.5) * CellY;
					LP.Z = CeilZ;
					LightPlacements.Add(LP);
				}
			}
		}
	}
	UE_LOG(LogLiminalSpace, Log, TEXT("Themes: '%s' placed %d theme lights"), *Theme, LightPlacements.Num());

	// theme furniture: physics-enabled office props randomly placed inside non-stair rooms on every floor.
	// Total target is a random number in [3 * lights, 9 * lights] using the pre-scaling light count
	// (BaseLightSlots capped at the old 128 limit), so the x1.5 light increase does not change furniture density.
	TArray<FThemeFurniturePlacement> FurniturePlacements;
	const int32 FurnitureLightBasis = FMath::Min(128, BaseLightSlots);
	const int32 TargetFurniture = (ThemeSel.FurnitureActors.Num() > 0 && LightPlacements.Num() > 0 && FurnitureLightBasis > 0)
		? FMath::Min(1152, RandInt(3 * FurnitureLightBasis, 9 * FurnitureLightBasis))
		: 0;
	if (TargetFurniture > 0)
	{
		struct FPlacedFurnitureBox
		{
			double X = 0.0;
			double Y = 0.0;
			double HX = 0.0;
			double HY = 0.0;
		};
		struct FGenFurnitureRoom
		{
			int32 Floor = 0;
			int32 RoomId = 0;
			TArray<int32> Cells;
			TArray<FPlacedFurnitureBox> Placed;
			bool bFull = false;
		};
		auto FurnitureFootprint = [](const FString& ClassPath, double& OutHX, double& OutHY, bool& bOutFourYaw)
		{
			const FString Lower = ClassPath.ToLower();
			if (Lower.Contains(TEXT("table")))
			{
				OutHX = 60.0; OutHY = 30.0; bOutFourYaw = false;
			}
			else if (Lower.Contains(TEXT("shelf")))
			{
				OutHX = 16.0; OutHY = 45.0; bOutFourYaw = false;
			}
			else if (Lower.Contains(TEXT("chair")))
			{
				OutHX = 23.0; OutHY = 23.0; bOutFourYaw = true;
			}
			else
			{
				OutHX = 40.0; OutHY = 40.0; bOutFourYaw = true;
			}
		};
		const double WallMargin = 15.0; // keep clear of wall centerlines (internal walls are 20 cm thick)
		const double WalkClear = 20.0;  // extra clearance around doorways/openings
		const double ItemGap = 20.0;    // gap between placed furniture boxes
		TArray<FGenFurnitureRoom> GenRooms;
		for (int32 f = 0; f < NF; ++f)
		{
			const int32 Base = f * Area;
			const int32 K = (f < RoomCounts.Num()) ? RoomCounts[f] : 0;
			const int32 StairRoom = (f < FloorStairRoom.Num()) ? FloorStairRoom[f] : -1;
			for (int32 r = 0; r < K; ++r)
			{
				if (r == StairRoom)
				{
					continue;
				}
				FGenFurnitureRoom GR;
				GR.Floor = f;
				GR.RoomId = r;
				for (int32 c = 0; c < Area; ++c)
				{
					if (Owner[Base + c] == r)
					{
						GR.Cells.Add(c);
					}
				}
				if (GR.Cells.Num() > 0)
				{
					GenRooms.Add(MoveTemp(GR));
				}
			}
		}
		// shuffle room order so leftover furniture is not always placed in the same rooms
		for (int32 i = GenRooms.Num() - 1; i > 0; --i)
		{
			const int32 j = RandInt(0, i);
			if (i != j)
			{
				GenRooms.Swap(i, j);
			}
		}
		auto TryPlaceFurniture = [&](FGenFurnitureRoom& GR, const FString* ForcedClass = nullptr) -> bool
		{
			const int32 f = GR.Floor;
			const int32 r = GR.RoomId;
			const int32 Base = f * Area;
			for (int32 Attempt = 0; Attempt < 100; ++Attempt)
			{
				const FString& ClassPath = (ForcedClass != nullptr)
					? *ForcedClass
					: ThemeSel.FurnitureActors[FMath::RandRange(0, ThemeSel.FurnitureActors.Num() - 1)];
				double HX = 0.0, HY = 0.0;
				bool bFourYaw = false;
				FurnitureFootprint(ClassPath, HX, HY, bFourYaw);
				const int32 YawSteps = bFourYaw ? 4 : 2;
				const double Yaw = 90.0 * RandInt(0, YawSteps - 1);
				if ((FMath::RoundToInt(Yaw) % 180) == 90)
				{
					Swap(HX, HY);
				}
				const int32 CellIdx = GR.Cells[RandInt(0, GR.Cells.Num() - 1)];
				const int32 Ci = CellIdx % NX;
				const int32 Cj = CellIdx / NX;
				const double JX = FMath::FRandRange(-6.0, 6.0);
				const double JY = FMath::FRandRange(-6.0, 6.0);
				const double CX = -static_cast<double>(D) * 0.5 + (static_cast<double>(Ci) + 0.5) * CellX + JX;
				const double CY = -static_cast<double>(W) * 0.5 + (static_cast<double>(Cj) + 0.5) * CellY + JY;
				bool bValid = true;
				// 1) the footprint expanded by WallMargin must lie entirely inside cells owned by this room
				{
					const double EX = HX + WallMargin, EY = HY + WallMargin;
					const double MinX = CX - EX, MaxX = CX + EX, MinY = CY - EY, MaxY = CY + EY;
					const int32 C0 = FMath::FloorToInt((MinX + static_cast<double>(D) * 0.5) / CellX);
					const int32 C1 = FMath::FloorToInt((MaxX + static_cast<double>(D) * 0.5) / CellX - 1e-6);
					const int32 R0 = FMath::FloorToInt((MinY + static_cast<double>(W) * 0.5) / CellY);
					const int32 R1 = FMath::FloorToInt((MaxY + static_cast<double>(W) * 0.5) / CellY - 1e-6);
					if (C0 < 0 || R0 < 0 || C1 >= NX || R1 >= NY)
					{
						bValid = false;
					}
					else
					{
						for (int32 rr = R0; rr <= R1 && bValid; ++rr)
						{
							for (int32 cc = C0; cc <= C1; ++cc)
							{
								if (Owner[Base + cc + rr * NX] != r)
								{
									bValid = false;
									break;
								}
							}
						}
					}
				}
				const double ClearHX = HX + WalkClear, ClearHY = HY + WalkClear;
				// 2) keep clear of doorless openings and WorldDoors / the ground-floor entrance
				if (bValid)
				{
					for (const FOpenEntry& Open : Opens)
					{
						if (Open.Floor != f)
						{
							continue;
						}
						if (Open.Axis == 0)
						{
							if (CX + ClearHX > Open.Plane - 100.0 && CX - ClearHX < Open.Plane + 100.0 &&
								CY + ClearHY > Open.Pos - 75.0 && CY - ClearHY < Open.Pos + 75.0)
							{
								bValid = false;
								break;
							}
						}
						else
						{
							if (CX + ClearHX > Open.Pos - 75.0 && CX - ClearHX < Open.Pos + 75.0 &&
								CY + ClearHY > Open.Plane - 100.0 && CY - ClearHY < Open.Plane + 100.0)
							{
								bValid = false;
								break;
							}
						}
					}
				}
				if (bValid)
				{
					for (const FDoorEntry& Door : Doors)
					{
						if (Door.Floor != f)
						{
							continue;
						}
						const double DP = static_cast<double>(Door.Pos);
						if (Door.Wall == 0)
						{
							if (CX + ClearHX > static_cast<double>(D) * 0.5 - 110.0 &&
								CY + ClearHY > DP - 80.0 && CY - ClearHY < DP + 80.0) { bValid = false; break; }
						}
						else if (Door.Wall == 1)
						{
							if (CX - ClearHX < -static_cast<double>(D) * 0.5 + 110.0 &&
								CY + ClearHY > DP - 80.0 && CY - ClearHY < DP + 80.0) { bValid = false; break; }
						}
						else if (Door.Wall == 2)
						{
							if (CY + ClearHY > static_cast<double>(W) * 0.5 - 110.0 &&
								CX + ClearHX > DP - 80.0 && CX - ClearHX < DP + 80.0) { bValid = false; break; }
						}
						else
						{
							if (CY - ClearHY < -static_cast<double>(W) * 0.5 + 110.0 &&
								CX + ClearHX > DP - 80.0 && CX - ClearHX < DP + 80.0) { bValid = false; break; }
						}
					}
					// entrance portal of the ground floor is always cut into wall 0 (+X) at Y = 0
					if (bValid && f == 0)
					{
						if (CX + ClearHX > static_cast<double>(D) * 0.5 - 110.0 &&
							CY + ClearHY > -80.0 && CY - ClearHY < 80.0)
						{
							bValid = false;
						}
					}
				}
				// 3) no overlap with already placed furniture in this room
				if (bValid)
				{
					for (const FPlacedFurnitureBox& P : GR.Placed)
					{
						if (FMath::Abs(CX - P.X) < HX + P.HX + ItemGap && FMath::Abs(CY - P.Y) < HY + P.HY + ItemGap)
						{
							bValid = false;
							break;
						}
					}
				}
				if (bValid)
				{
					FThemeFurniturePlacement FP;
					FP.ActorClass = ClassPath;
					FP.X = CX;
					FP.Y = CY;
					FP.Z = FloorBaseZ[f] + 1.0;
					FP.Yaw = Yaw;
					FurniturePlacements.Add(FP);
					FPlacedFurnitureBox Box;
					Box.X = CX; Box.Y = CY; Box.HX = HX; Box.HY = HY;
					GR.Placed.Add(Box);
					return true;
				}
			}
			return false;
		};
		// One animated enemy chair per generated building: reserve one furniture slot for BP_ChairEnemy
		// (skeletal mesh + animations, no physics/damage yet) in a random non-stair room on a random floor.
		if (GenRooms.Num() > 0)
		{
			const FString EnemyChairClass = TEXT("/Game/Furniture/Blueprints/BP_ChairEnemy.BP_ChairEnemy_C");
			const int32 StartRoom = RandInt(0, GenRooms.Num() - 1);
			for (int32 Attempt = 0; Attempt < GenRooms.Num(); ++Attempt)
			{
				FGenFurnitureRoom& GR = GenRooms[(StartRoom + Attempt) % GenRooms.Num()];
				if (TryPlaceFurniture(GR, &EnemyChairClass))
				{
					break;
				}
			}
		}
		// round-robin passes: every room with free space gets one attempt per pass until target or all rooms full
		bool bProgress = true;
		while (FurniturePlacements.Num() < TargetFurniture && bProgress)
		{
			bProgress = false;
			for (FGenFurnitureRoom& GR : GenRooms)
			{
				if (FurniturePlacements.Num() >= TargetFurniture)
				{
					break;
				}
				if (GR.bFull)
				{
					continue;
				}
				if (TryPlaceFurniture(GR))
				{
					bProgress = true;
				}
				else
				{
					GR.bFull = true;
				}
			}
		}
	}
	UE_LOG(LogLiminalSpace, Log, TEXT("Themes: '%s' placed %d theme furniture (target %d, lights %d)"), *Theme, FurniturePlacements.Num(), TargetFurniture, LightPlacements.Num());

	FString J;
	J.Reserve(8192);
	J += TEXT("{\"name\":\"Procedural Hall ");
	J += FString::FromInt(HallNumber);
	J += TEXT("\",\"building\":true");
	J += FString::Printf(TEXT(",\"theme\":\"%s\""), *EscapeThemeJson(Theme));
	J += TEXT(",\"width\":");
	J += FormatMeters(W);
	J += TEXT(",\"depth\":");
	J += FormatMeters(D);
	J += TEXT(",\"height\":");
	J += FormatMeters(FMath::RoundToInt(TotalHeightCm));
	J += TEXT(",\"floors\":");
	J += FString::FromInt(NF);
	for (int32 pf = 0; pf < NF; ++pf)
	{
		J += FString::Printf(TEXT(",\"floor_base%d\":%.0f"), pf, FloorBaseZ[pf]);
		J += FString::Printf(TEXT(",\"floor_ceil%d\":%.0f"), pf, FloorCeilZ[pf]);
	}
	J += TEXT(",\"grid_nx\":");
	J += FString::FromInt(NX);
	J += TEXT(",\"grid_ny\":");
	J += FString::FromInt(NY);
	for (int32 pf = 0; pf < NF; ++pf)
	{
		J += FString::Printf(TEXT(",\"cellmap%d\":\"%s\""), pf, *Maps[pf]);
		J += FString::Printf(TEXT(",\"room_count%d\":%d"), pf, RoomCounts[pf]);
	}
	J += TEXT(",\"stair_axis\":0");
	J += FString::Printf(TEXT(",\"stair_x\":%d"), SX);
	J += FString::Printf(TEXT(",\"stair_x2\":%d"), SX2);
	J += FString::Printf(TEXT(",\"stair_y\":%d"), StairY);
	J += FString::Printf(TEXT(",\"stair_y2\":%d"), StairY2);
	J += FString::Printf(TEXT(",\"stair_len\":%d"), SXLen);
	J += FString::Printf(TEXT(",\"open_count\":%d"), Opens.Num());
	for (int32 oi = 0; oi < Opens.Num(); ++oi)
	{
		const FOpenEntry& Open = Opens[oi];
		const int32 Num = oi + 1;
		J += FString::Printf(TEXT(",\"open%d_floor\":%d"), Num, Open.Floor);
		J += FString::Printf(TEXT(",\"open%d_axis\":%d"), Num, Open.Axis);
		J += FString::Printf(TEXT(",\"open%d_plane\":%d"), Num, Open.Plane);
		J += FString::Printf(TEXT(",\"open%d_pos\":%d"), Num, Open.Pos);
	}
	J += FString::Printf(TEXT(",\"door_count\":%d"), Doors.Num());
	for (int32 di = 0; di < Doors.Num(); ++di)
	{
		const FDoorEntry& Door = Doors[di];
		const int32 Num = di + 1;
		J += FString::Printf(TEXT(",\"door%d_floor\":%d"), Num, Door.Floor);
		J += FString::Printf(TEXT(",\"door%d_wall\":%d"), Num, Door.Wall);
		J += FString::Printf(TEXT(",\"door%d_pos\":%d"), Num, Door.Pos);
	}
	J += FString::Printf(TEXT(",\"floor_color\":\"%s\""), FloorC);
	J += TEXT(",\"floor_material\":\"concrete\"");
	J += FString::Printf(TEXT(",\"ceiling_color\":\"%s\""), CeilC);
	J += TEXT(",\"ceiling_material\":\"plaster\"");
	J += FString::Printf(TEXT(",\"wall_north_color\":\"%s\""), WallC);
	J += TEXT(",\"wall_north_material\":\"paint\"");
	J += FString::Printf(TEXT(",\"wall_east_color\":\"%s\""), WallC);
	J += TEXT(",\"wall_east_material\":\"paint\"");
	J += FString::Printf(TEXT(",\"wall_south_color\":\"%s\""), WallC);
	J += TEXT(",\"wall_south_material\":\"paint\"");
	J += FString::Printf(TEXT(",\"wall_west_color\":\"%s\""), WallC);
	J += TEXT(",\"wall_west_material\":\"paint\"");
	if (!ThemeSel.FloorMaterial.IsEmpty())
	{
		J += FString::Printf(TEXT(",\"floor_material_asset\":\"%s\""), *EscapeThemeJson(ThemeSel.FloorMaterial));
	}
	if (!ThemeSel.CeilingMaterial.IsEmpty())
	{
		J += FString::Printf(TEXT(",\"ceiling_material_asset\":\"%s\""), *EscapeThemeJson(ThemeSel.CeilingMaterial));
	}
	if (!ThemeSel.WallMaterial.IsEmpty())
	{
		J += FString::Printf(TEXT(",\"wall_material_asset\":\"%s\""), *EscapeThemeJson(ThemeSel.WallMaterial));
	}
	J += FString::Printf(TEXT(",\"theme_light_count\":%d"), LightPlacements.Num());
	for (int32 li = 0; li < LightPlacements.Num(); ++li)
	{
		const FThemeLightPlacement& LP = LightPlacements[li];
		const int32 Num = li + 1;
		J += FString::Printf(TEXT(",\"theme_light%d_class\":\"%s\""), Num, *EscapeThemeJson(LP.ActorClass));
		J += FString::Printf(TEXT(",\"theme_light%d_x\":%.2f"), Num, LP.X);
		J += FString::Printf(TEXT(",\"theme_light%d_y\":%.2f"), Num, LP.Y);
		J += FString::Printf(TEXT(",\"theme_light%d_z\":%.2f"), Num, LP.Z);
	}
	J += FString::Printf(TEXT(",\"theme_furniture_count\":%d"), FurniturePlacements.Num());
	for (int32 fi = 0; fi < FurniturePlacements.Num(); ++fi)
	{
		const FThemeFurniturePlacement& FP = FurniturePlacements[fi];
		const int32 Num = fi + 1;
		J += FString::Printf(TEXT(",\"theme_furniture%d_class\":\"%s\""), Num, *EscapeThemeJson(FP.ActorClass));
		J += FString::Printf(TEXT(",\"theme_furniture%d_x\":%.2f"), Num, FP.X);
		J += FString::Printf(TEXT(",\"theme_furniture%d_y\":%.2f"), Num, FP.Y);
		J += FString::Printf(TEXT(",\"theme_furniture%d_z\":%.2f"), Num, FP.Z);
		J += FString::Printf(TEXT(",\"theme_furniture%d_yaw\":%.1f"), Num, FP.Yaw);
	}
	J += TEXT("}");
	return J;
}
