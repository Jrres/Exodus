#include "ExoData.h"

namespace
{
	FLinearColor Hex(const TCHAR* H) { return FLinearColor(FColor::FromHex(H)); }

	const FExoResInfo GRes[ExoNumRes] = {
		{ TEXT("Iron"),            Hex(TEXT("A7B0BA")), 0 },
		{ TEXT("Copper"),          Hex(TEXT("E08A4F")), 0 },
		{ TEXT("Fuel Ice"),        Hex(TEXT("7FD8FF")), 0 },
		{ TEXT("Titanium"),        Hex(TEXT("E6EEF6")), 1 },
		{ TEXT("Silicon"),         Hex(TEXT("7F9CFF")), 1 },
		{ TEXT("Iridium"),         Hex(TEXT("FFE066")), 2 },
		{ TEXT("Plasma"),          Hex(TEXT("FF5FA2")), 2 },
		{ TEXT("Xenotech"),        Hex(TEXT("5DFF9B")), 3 },
		{ TEXT("Quantum Crystal"), Hex(TEXT("C08CFF")), 3 },
		{ TEXT("Dark Matter"),     Hex(TEXT("7A52FF")), 4 },
		{ TEXT("Void Shard"),      Hex(TEXT("FF3355")), 5 },
	};

	// Signature resource pair per tier (crafting recipes are built from these).
	const EExoRes GTierRes[6][2] = {
		{ EExoRes::Iron, EExoRes::Copper },
		{ EExoRes::Titanium, EExoRes::Silicon },
		{ EExoRes::Iridium, EExoRes::Plasma },
		{ EExoRes::Xenotech, EExoRes::Quantum },
		{ EExoRes::DarkMatter, EExoRes::DarkMatter },
		{ EExoRes::VoidShard, EExoRes::VoidShard },
	};

	const FExoSlotInfo GSlots[ExoNumSlots] = {
		{ TEXT("Defensive Hull"), TEXT("Max hull integrity and armor"), 0, 0, 6, false },
		{ TEXT("Energy Shield"),  TEXT("Shield capacity and recharge"), 1, 0, 6, false },
		{ TEXT("Weapon Systems"), TEXT("Damage, fire rate, extra cannons at Mk II/IV/VI"), 0, 0, 6, false },
		{ TEXT("Missile Pods"),   TEXT("Homing missiles (Right Mouse)"), 1, 0, 6, false },
		{ TEXT("Thrusters"),      TEXT("Top speed, acceleration, boost, fuel tank"), 0, 0, 6, true },
		{ TEXT("Aero Frame"),     TEXT("Handling and dash cooldown"), 1, 0, 6, false },
		{ TEXT("Cargo Bay"),      TEXT("Inventory space"), 0, 0, 6, false },
		{ TEXT("Mining Rig"),     TEXT("Damage vs asteroids and ore yield"), 1, 0, 6, false },
		{ TEXT("Hazard Plating"), TEXT("Protection from radiation and star heat"), 0, 0, 5, false },
		{ TEXT("Scanner Array"),  TEXT("Radar range. Mk VI detects habitable worlds"), 1, 0, 6, false },
		{ TEXT("Hyperdrive"),     TEXT("Long-range jumps (J). Needs Tier II materials"), 1, 2, 4, true },
	};

	const FExoNpcInfo GNpcs[(int32)EExoNpc::MAX] = {
		// Name                    base  hp     speed  dmg  rate range  radius color                xp    loot bolt   melee  static missiles spread
		{ TEXT("Rogue Drone"),     1,    50,    3000,  6,   1.4f, 9000,  180, Hex(TEXT("FF5A4F")), 15,  3,  9000,  false, false, false, 1 },
		{ TEXT("Rogue Raider"),    1,    160,   3200,  10,  2.0f, 10000, 260, Hex(TEXT("FF9A3C")), 40,  5,  10000, false, false, false, 1 },
		{ TEXT("Alien Swarmer"),   2,    110,   4400,  18,  0.f,  0,     200, Hex(TEXT("7DFF6A")), 45,  4,  0,     true,  false, false, 1 },
		{ TEXT("Xeno Hunter"),     3,    420,   3700,  18,  2.2f, 11000, 330, Hex(TEXT("3DFFC8")), 120, 7,  12000, false, false, false, 1 },
		{ TEXT("Xeno Warden"),     4,    1100,  2700,  28,  1.6f, 12000, 480, Hex(TEXT("C46BFF")), 300, 11, 11000, false, false, true,  1 },
		{ TEXT("Void Leviathan"),  5,    3200,  2400,  40,  1.2f, 13000, 800, Hex(TEXT("FF2244")), 900, 20, 10000, false, false, false, 5 },
		{ TEXT("Ruin Sentinel"),   1,    260,   0,     12,  1.5f, 11000, 280, Hex(TEXT("FFD34F")), 60,  5,  10000, false, true,  false, 1 },
	};

	const EExoNpc GTierNpcs[6][3] = {
		{ EExoNpc::Drone, EExoNpc::Drone, EExoNpc::Drone },
		{ EExoNpc::Drone, EExoNpc::Drone, EExoNpc::Raider },
		{ EExoNpc::Raider, EExoNpc::Drone, EExoNpc::Swarmer },
		{ EExoNpc::Swarmer, EExoNpc::Hunter, EExoNpc::Raider },
		{ EExoNpc::Hunter, EExoNpc::Warden, EExoNpc::Swarmer },
		{ EExoNpc::Warden, EExoNpc::Leviathan, EExoNpc::Hunter },
	};
}

const FExoResInfo& ExoData::Res(EExoRes R) { return GRes[FMath::Clamp((int32)R, 0, ExoNumRes - 1)]; }
FString ExoData::ResName(EExoRes R) { return Res(R).Name; }

const TArray<FExoZone>& ExoData::Zones()
{
	static const TArray<FExoZone> Z = {
		{ 0, TEXT("Ark Haven"),        TEXT("SAFE ZONE"), 60000.0,   0, true,  Hex(TEXT("1B3A6B")) },
		{ 1, TEXT("Debris Belt"),      TEXT("TIER I"),    150000.0,  0, false, Hex(TEXT("1F5560")) },
		{ 2, TEXT("Frontier Expanse"), TEXT("TIER II"),   280000.0,  1, false, Hex(TEXT("4A2A6B")) },
		{ 3, TEXT("Shattered Reach"),  TEXT("TIER III"),  450000.0,  2, false, Hex(TEXT("6B2347")) },
		{ 4, TEXT("Xeno Dominion"),    TEXT("TIER IV"),   700000.0,  3, false, Hex(TEXT("1D6B45")) },
		{ 5, TEXT("The Deep Void"),    TEXT("TIER V"),    1.0e12,    4, false, Hex(TEXT("4A0A18")) },
	};
	return Z;
}

const FExoZone& ExoData::ZoneForRadius(double R)
{
	for (const FExoZone& Z : Zones()) if (R < Z.OuterRadius) return Z;
	return Zones().Last();
}
const FExoZone& ExoData::ZoneAt(const FVector& P) { return ZoneForRadius(FVector2D(P.X, P.Y).Size()); }
double ExoData::SafeRadius() { return Zones()[0].OuterRadius; }

const FExoSlotInfo& ExoData::Slot(EExoSlot S) { return GSlots[FMath::Clamp((int32)S, 0, ExoNumSlots - 1)]; }
int32 ExoData::SlotMax(EExoSlot S) { return Slot(S).Max; }
int32 ExoData::UpgradeTier(EExoSlot S, int32 L) { return FMath::Clamp(L + Slot(S).Offset - 1, 0, 5); }

TArray<TPair<EExoRes, int32>> ExoData::UpgradeCost(EExoSlot S, int32 L)
{
	const FExoSlotInfo& I = Slot(S);
	const int32 T = UpgradeTier(S, L);
	TMap<EExoRes, int32> Cost;
	auto Add = [&Cost](EExoRes R, int32 N) { Cost.FindOrAdd(R) += N; };
	Add(GTierRes[T][I.Pref], 10 + 6 * T);
	if (GTierRes[T][0] != GTierRes[T][1]) Add(GTierRes[T][1 - I.Pref], 5 + 3 * T);
	if (T >= 1) Add(GTierRes[T - 1][I.Pref], 16 + 6 * T);
	Add(EExoRes::Iron, 15 + 10 * T);
	if (I.bFuel) Add(EExoRes::Fuel, 12 + 8 * T);
	TArray<TPair<EExoRes, int32>> Out;
	for (const auto& KV : Cost) Out.Emplace(KV.Key, KV.Value);
	Out.Sort([](const TPair<EExoRes, int32>& A, const TPair<EExoRes, int32>& B) { return (int32)A.Key > (int32)B.Key; });
	return Out;
}

FString ExoData::MarkName(int32 L)
{
	static const TCHAR* R[] = { TEXT("I"), TEXT("II"), TEXT("III"), TEXT("IV"), TEXT("V"), TEXT("VI"), TEXT("VII") };
	return L <= 0 ? FString(TEXT("Stock")) : FString::Printf(TEXT("Mk %s"), R[FMath::Clamp(L - 1, 0, 6)]);
}

EExoRes ExoData::PickResource(FRandomStream& Rng, int32 Tier)
{
	// Mostly current-tier and previous-tier materials, a little of everything below, some fuel.
	TArray<TPair<EExoRes, float>> Table;
	for (int32 T = 0; T <= FMath::Min(Tier, 5); T++)
	{
		const float W = T == Tier ? 4.f : T == Tier - 1 ? 3.f : 1.f;
		Table.Emplace(GTierRes[T][0], W);
		if (GTierRes[T][1] != GTierRes[T][0]) Table.Emplace(GTierRes[T][1], W);
	}
	Table.Emplace(EExoRes::Fuel, 2.f);
	float Total = 0;
	for (const auto& E : Table) Total += E.Value;
	float Roll = Rng.FRand() * Total;
	for (const auto& E : Table) { Roll -= E.Value; if (Roll <= 0) return E.Key; }
	return Table.Last().Key;
}

void ExoData::RollLoot(FRandomStream& Rng, int32 Tier, int32 Size, FExoInventory& Out)
{
	const int32 Picks = 2 + Rng.RandRange(0, 1);
	for (int32 i = 0; i < Picks; i++)
		Out.Add(PickResource(Rng, FMath::Min(Tier, 5)), FMath::CeilToInt(Size * (0.5f + Rng.FRand())));
}

int32 ExoData::XpForLevel(int32 Level) { return FMath::FloorToInt(120.f * FMath::Pow((float)FMath::Max(1, Level), 1.6f)); }

FExoShipStats ExoData::ComputeStats(const TArray<uint8>& Comp, int32 PilotLevel)
{
	auto C = [&Comp](EExoSlot S) -> float { return Comp.IsValidIndex((int32)S) ? (float)Comp[(int32)S] : 0.f; };
	const float Lv = 1.f + 0.02f * (FMath::Max(1, PilotLevel) - 1);
	const float W = C(EExoSlot::Weapons);
	FExoShipStats S;
	S.MaxHull = FMath::RoundToFloat((100 + 80 * C(EExoSlot::Hull)) * Lv);
	S.Armor = 0.05f * C(EExoSlot::Hull);
	S.MaxShield = 30 + 60 * C(EExoSlot::Shield);
	S.ShieldRegen = 5 + 4 * C(EExoSlot::Shield);
	S.ShieldDelay = FMath::Max(1.2f, 3 - 0.3f * C(EExoSlot::Shield));
	S.MaxSpeed = 2800 + 450 * C(EExoSlot::Thrusters) + 120 * C(EExoSlot::Aero);
	S.Accel = 6000 + 900 * C(EExoSlot::Thrusters) + 700 * C(EExoSlot::Aero);
	S.Braking = 3000 + 700 * C(EExoSlot::Aero);
	S.BoostMult = 1.55f + 0.05f * C(EExoSlot::Thrusters);
	S.DashImpulse = 5000 + 400 * C(EExoSlot::Aero);
	S.DashCooldown = FMath::Max(0.9f, 3 - 0.35f * C(EExoSlot::Aero));
	S.FuelCap = 100 + 25 * C(EExoSlot::Thrusters) + 10 * C(EExoSlot::Cargo);
	S.Guns = 1 + (W >= 2) + (W >= 4) + (W >= 6);
	S.Damage = (9 + 6 * W) * Lv * (S.Guns > 1 ? 0.7f : 1.f);
	S.FireRate = 5 + 0.5f * W;
	S.BoltSpeed = 18000 + 1200 * W;
	S.MissileCount = C(EExoSlot::Missiles) > 0 ? 1 + FMath::FloorToInt(C(EExoSlot::Missiles) / 2) : 0;
	S.MissileDamage = (25 + 18 * C(EExoSlot::Missiles)) * Lv;
	S.MissileCooldown = FMath::Max(1.5f, 4 - 0.35f * C(EExoSlot::Missiles));
	S.Cargo = 60 + 55 * (int32)C(EExoSlot::Cargo);
	S.MineMult = 1 + 0.6f * C(EExoSlot::Mining);
	S.YieldMult = 1 + 0.35f * C(EExoSlot::Mining);
	S.Hazard = (int32)C(EExoSlot::Hazard);
	S.Radar = 40000 + 12000 * C(EExoSlot::Scanner);
	S.bGenesis = C(EExoSlot::Scanner) >= 6;
	S.Hyper = (int32)C(EExoSlot::Hyperdrive);
	S.HyperRange = 60000 + 45000 * C(EExoSlot::Hyperdrive);
	S.HyperCooldown = FMath::Max(12.f, 40 - 7 * C(EExoSlot::Hyperdrive));
	S.HyperFuel = 35;
	return S;
}

int32 ExoData::ShipClass(const TArray<uint8>& Comp)
{
	int32 Sum = 0;
	for (int32 i = 0; i < ExoNumSlots && i < Comp.Num(); i++)
		if (Comp[i] > 0) Sum += Comp[i] + GSlots[i].Offset;
	return Sum;
}

FLinearColor ExoData::ClassColor(int32 Class)
{
	return Class < 6 ? Hex(TEXT("FFB347")) : Class < 14 ? Hex(TEXT("4FD1FF")) : Class < 24 ? Hex(TEXT("7DFF9B")) : Class < 34 ? Hex(TEXT("C77DFF")) : Hex(TEXT("FF4FD8"));
}

const FExoNpcInfo& ExoData::Npc(EExoNpc T) { return GNpcs[FMath::Clamp((int32)T, 0, (int32)EExoNpc::MAX - 1)]; }

EExoNpc ExoData::PickNpcForTier(FRandomStream& Rng, int32 Tier)
{
	return GTierNpcs[FMath::Clamp(Tier, 0, 5)][Rng.RandRange(0, 2)];
}
