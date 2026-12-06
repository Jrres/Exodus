#include "ExoWorldGen.h"
#include "ExoData.h"

namespace
{
	const TCHAR* Syl[] = { TEXT("ka"), TEXT("ve"), TEXT("lo"), TEXT("rin"), TEXT("tho"), TEXT("xa"), TEXT("mi"), TEXT("zu"), TEXT("or"), TEXT("an"), TEXT("eth"), TEXT("qui"),
		TEXT("dra"), TEXT("sol"), TEXT("nex"), TEXT("ul"), TEXT("pra"), TEXT("tor"), TEXT("vey"), TEXT("is"), TEXT("cal"), TEXT("ny"), TEXT("os"), TEXT("ter") };
	const TCHAR* Suffix[] = { TEXT("I"), TEXT("II"), TEXT("III"), TEXT("IV"), TEXT("Prime"), TEXT("b"), TEXT("c"), TEXT("Major") };

	FString GenName(FRandomStream& R)
	{
		FString S;
		const int32 N = 2 + R.RandRange(0, 1);
		for (int32 i = 0; i < N; i++) S += Syl[R.RandRange(0, UE_ARRAY_COUNT(Syl) - 1)];
		S[0] = FChar::ToUpper(S[0]);
		if (R.FRand() < 0.5f) S += FString(TEXT(" ")) + Suffix[R.RandRange(0, UE_ARRAY_COUNT(Suffix) - 1)];
		return S;
	}

	FLinearColor WGHex(const TCHAR* H) { return FLinearColor(FColor::FromHex(H)); }

	struct FPlanetType { const TCHAR* Kind; int32 MinTier; EExoRes A; EExoRes B; const TCHAR* C1; const TCHAR* C2; };
	const FPlanetType PlanetTypes[] = {
		{ TEXT("rocky"),   1, EExoRes::Titanium,  EExoRes::Iron,       TEXT("9A8A78"), TEXT("4D4038") },
		{ TEXT("ice"),     1, EExoRes::Fuel,      EExoRes::Silicon,    TEXT("D2EFFF"), TEXT("5A90C8") },
		{ TEXT("lava"),    2, EExoRes::Iridium,   EExoRes::Plasma,     TEXT("FF8A3A"), TEXT("4A1208") },
		{ TEXT("toxic"),   3, EExoRes::Xenotech,  EExoRes::Quantum,    TEXT("B4FF6A"), TEXT("24501A") },
		{ TEXT("crystal"), 4, EExoRes::Quantum,   EExoRes::DarkMatter, TEXT("E2B8FF"), TEXT("3F2470") },
		{ TEXT("void"),    5, EExoRes::VoidShard, EExoRes::DarkMatter, TEXT("FF5A7A"), TEXT("18040C") },
	};
	const TCHAR* StarColors[] = { TEXT("FFF4D6"), TEXT("FFD27A"), TEXT("FF9B5A"), TEXT("A9D4FF"), TEXT("FFFFFF") };

	void AddField(FExoSectorData& S, FRandomStream& R, int32 Count, const FVector& Center, float Spread)
	{
		const double S0 = ExoData::SectorSize;
		const FVector Origin(S.Key.X * S0, S.Key.Y * S0, 0);
		const float Margin = 1200.f;
		for (int32 i = 0; i < Count; i++)
		{
			const float A = R.FRand() * 2 * PI, D = Spread * FMath::Sqrt(R.FRand());
			FVector P = Center + FVector(FMath::Cos(A) * D, FMath::Sin(A) * D, (R.FRand() - 0.5f) * Spread * 0.5f);
			P.X = FMath::Clamp(P.X, Origin.X + Margin, Origin.X + S0 - Margin);
			P.Y = FMath::Clamp(P.Y, Origin.Y + Margin, Origin.Y + S0 - Margin);
			FExoAsteroidData Ast;
			Ast.Radius = 180.f + R.FRand() * R.FRand() * 600.f;
			Ast.Location = P;
			Ast.Scale = FVector(0.75f + R.FRand() * 0.45f, 0.75f + R.FRand() * 0.45f, 0.7f + R.FRand() * 0.4f) * (Ast.Radius / 50.f);
			Ast.Rotation = FRotator(R.FRand() * 360, R.FRand() * 360, R.FRand() * 360);
			Ast.Res = ExoData::PickResource(R, S.Tier);
			Ast.MaxHp = (Ast.Radius / 10.f) * 2.2f * (1 + S.Tier * 0.6f);
			S.Asteroids.Add(Ast);
		}
	}
}

uint32 ExoWorldGen::Hash(int32 Seed, int32 X, int32 Y)
{
	uint32 H = (uint32)Seed ^ ((uint32)X * 0x27d4eb2dU) ^ ((uint32)Y * 0x165667b1U);
	H = (H ^ (H >> 15)) * 0x85ebca6bU;
	H = (H ^ (H >> 13)) * 0xc2b2ae35U;
	return H ^ (H >> 16);
}

FIntPoint ExoWorldGen::SectorOf(const FVector& P)
{
	return FIntPoint(FMath::FloorToInt(P.X / ExoData::SectorSize), FMath::FloorToInt(P.Y / ExoData::SectorSize));
}

FVector ExoWorldGen::SectorCenter(FIntPoint K)
{
	return FVector((K.X + 0.5) * ExoData::SectorSize, (K.Y + 0.5) * ExoData::SectorSize, 0);
}

bool ExoWorldGen::IsHabitable(int32 Seed, FIntPoint K)
{
	if (ExoData::ZoneAt(SectorCenter(K)).Tier < 4) return false;
	FRandomStream R((int32)Hash(Seed ^ 0x5eed5eed, K.X, K.Y));
	return R.FRand() < 0.0018f;
}

TSharedRef<FExoSectorData> ExoWorldGen::Generate(int32 Seed, FIntPoint K)
{
	TSharedRef<FExoSectorData> Out = MakeShared<FExoSectorData>();
	FExoSectorData& S = *Out;
	S.Key = K;
	FRandomStream R((int32)Hash(Seed, K.X, K.Y));
	const double S0 = ExoData::SectorSize;
	const FVector Center = SectorCenter(K);
	const double Dist = FVector2D(Center.X, Center.Y).Size();
	S.Tier = ExoData::ZoneForRadius(Dist).Tier;
	const FVector BodyPos = Center + FVector((R.FRand() - 0.5f) * 5000, (R.FRand() - 0.5f) * 5000, (R.FRand() - 0.5f) * 4000);
	const FString Id = FString::Printf(TEXT("%d_%d"), K.X, K.Y);

	if (IsHabitable(Seed, K))
	{
		FExoBodyData B;
		B.Type = EExoBody::Planet; B.bHabitable = true; B.Location = BodyPos; B.Radius = 6500;
		B.Name = FString(TEXT("New ")) + GenName(R);
		B.C1 = WGHex(TEXT("3FA9FF")); B.C2 = WGHex(TEXT("2FB35A"));
		B.ResA = EExoRes::Quantum; B.ResB = EExoRes::Xenotech; B.Id = Id;
		S.Bodies.Add(B);
		return Out;
	}
	if (Dist < ExoData::StationClearRadius) return Out;

	float Acc = 0;
	const float Roll = R.FRand();
	auto Pick = [&Acc, Roll](float P) { Acc += P; return Roll < Acc; };
	const int32 T = S.Tier;

	if (T >= 3 && Pick(0.012f * (T - 2)))
	{
		FExoBodyData B;
		B.Type = EExoBody::BlackHole; B.Location = BodyPos; B.Radius = 1200.f + 200.f * T; B.Pull = 36000.f;
		B.Name = FString(TEXT("Singularity ")) + GenName(R);
		B.C1 = FLinearColor::Black; B.C2 = WGHex(TEXT("FF9A50"));
		B.ResA = EExoRes::DarkMatter; B.ResB = T >= 5 ? EExoRes::VoidShard : EExoRes::Quantum; B.Id = Id;
		S.Bodies.Add(B);
	}
	else if (T >= 2 && Pick(0.03f))
	{
		FExoBodyData B;
		B.Type = EExoBody::Star; B.Location = BodyPos; B.Radius = 4000.f + R.FRand() * 2500.f; B.Heat = T;
		B.Name = GenName(R);
		B.C1 = WGHex(StarColors[R.RandRange(0, UE_ARRAY_COUNT(StarColors) - 1)]); B.C2 = B.C1;
		B.ResA = EExoRes::Plasma; B.ResB = T >= 4 ? EExoRes::Quantum : EExoRes::Iridium; B.Id = Id;
		S.Bodies.Add(B);
	}
	else if (T >= 1 && Pick(0.06f))
	{
		TArray<const FPlanetType*> Options;
		for (const FPlanetType& P : PlanetTypes) if (P.MinTier <= T) Options.Add(&P);
		const FPlanetType* P = Options[R.RandRange(0, Options.Num() - 1)];
		FExoBodyData B;
		B.Type = EExoBody::Planet; B.Location = BodyPos; B.Radius = 3000.f + R.FRand() * 3500.f;
		B.Name = GenName(R); B.C1 = WGHex(P->C1); B.C2 = WGHex(P->C2); B.ResA = P->A; B.ResB = P->B;
		B.bRing = R.FRand() < 0.35f; B.Id = Id;
		S.Bodies.Add(B);
	}
	else if (T >= 1 && Pick(0.045f + 0.01f * T))
	{
		FExoSiteData Site;
		Site.Type = EExoSite::Ruin; Site.Location = BodyPos; Site.Tier = T; Site.Size = 1 + R.RandRange(0, 1);
		const int32 N = 5 + R.RandRange(0, 5);
		for (int32 i = 0; i < N; i++)
		{
			const FVector Off((R.FRand() - 0.5f) * 5000, (R.FRand() - 0.5f) * 5000, (R.FRand() - 0.5f) * 2000);
			const FRotator Rot(R.FRand() * 40 - 20, R.FRand() * 360, R.FRand() * 40 - 20);
			const FVector Scl(6 + R.FRand() * 16, 2 + R.FRand() * 5, 2 + R.FRand() * 8);
			Site.Pieces.Add(FTransform(Rot, Off, Scl));
		}
		S.Sites.Add(Site);
	}
	else if (T >= 1 && Pick(0.07f))
	{
		FExoSiteData Site;
		Site.Type = EExoSite::Wreck; Site.Location = BodyPos; Site.Tier = T; Site.Size = 1;
		const FRotator Base(0, R.FRand() * 360, R.FRand() * 30);
		Site.Pieces.Add(FTransform(Base, FVector::ZeroVector, FVector(14, 4, 3)));
		Site.Pieces.Add(FTransform(Base + FRotator(10, 25, 0), Base.RotateVector(FVector(-1300, 500, 0)), FVector(6, 9, 1)));
		Site.Pieces.Add(FTransform(Base + FRotator(-20, -40, 15), Base.RotateVector(FVector(900, -700, 200)), FVector(4, 3, 3)));
		S.Sites.Add(Site);
		AddField(S, R, 3 + R.RandRange(0, 3), BodyPos, 5500);
	}
	else if (Pick(T == 0 ? 1.f : 0.55f))
	{
		const int32 N = (T == 0 ? 8 : 5) + R.RandRange(0, 8) + T;
		const FVector FieldCenter(K.X * S0 + 4500 + R.FRand() * (S0 - 9000), K.Y * S0 + 4500 + R.FRand() * (S0 - 9000), (R.FRand() - 0.5f) * 3000);
		AddField(S, R, N, FieldCenter, 3500 + R.FRand() * 4000);
	}
	return Out;
}

bool ExoWorldGen::FindNearestHabitable(int32 Seed, const FVector& From, int32 MaxRing, FVector& OutLocation)
{
	const FIntPoint C = SectorOf(From);
	double Best = TNumericLimits<double>::Max();
	bool bFound = false;
	for (int32 Ring = 0; Ring <= MaxRing; Ring++)
	{
		for (int32 DX = -Ring; DX <= Ring; DX++)
		{
			for (int32 DY = -Ring; DY <= Ring; DY++)
			{
				if (FMath::Max(FMath::Abs(DX), FMath::Abs(DY)) != Ring) continue;
				const FIntPoint K(C.X + DX, C.Y + DY);
				if (!IsHabitable(Seed, K)) continue;
				const FVector P = SectorCenter(K);
				const double D = FVector::Dist2D(P, From);
				if (D < Best) { Best = D; OutLocation = P; bFound = true; }
			}
		}
		if (bFound && Ring * ExoData::SectorSize > Best + ExoData::SectorSize) break;
	}
	return bFound;
}
