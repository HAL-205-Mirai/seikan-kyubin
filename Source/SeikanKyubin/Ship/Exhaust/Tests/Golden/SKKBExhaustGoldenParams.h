// Proto commit 3ee52f3 (the look); exported by scripts/export-ue-golden.mjs at proto commit ca404eb.
#pragma once

namespace SKKBExhaustGolden {

struct FSrgb { uint8 R, G, B; };

struct FColourRow { double Throttle, Burner, WarpMix, WarpPhase;
    double Core[3], Teeth[3], Deep[3], NozzleTint[3], Thruster[3], Light[3], RootCore[3], RootRim[3], Sparkle[5][3]; };
struct FWarpSlotRow { double Hue, UiScale, Val; double Rgb[3]; };
struct FRngRow { uint32 Step, Salt; double Values[8]; };
struct FRolledPiece { bool bCentral; int32 Tier; double PhiCenter, HalfArc, LenJitter, FlareJitter, ThickMult, ArchDepth,
    LeanX, LeanY, SpikeA[3], SpikeB[3], Seed; };
struct FRolledSparkle { bool bActive; double X, Y, Z, Size, Alpha; };
struct FRollRow { uint32 Step; FRolledPiece Pieces[13]; FRolledSparkle Sparkles[5]; };
struct FPieceUniforms { bool bVisible; int32 RenderOrder; double AnchorDz; // mesh.position.z - NOZZLE.exitZ
    double IsCentral, PhiCenter, HalfArc, RootRadius, RootThick, MinTipThick, Length, FlareSlope, ArchDepth,
    LeanX, LeanY, SpikeA[3], SpikeB[3], Seed, SkirtIndex, TeethAmp, PieceFade, Intensity; };
struct FScaleRow { uint32 Step; double Throttle, Burner; FPieceUniforms Pieces[13];
    bool bRootGlowVisible; double RootGlowWidth, RootGlowDepth, RootGlowPower, RootGlowDz;
    double SparkleFade; bool bSparkleVisible[5]; double SparkleAlpha[5], SparkleSize[5], SparkleOffset[5][3]; };
struct FVertexSample { int32 Piece, IU, IA; double Position[3];   // relative to the nozzle exit, P, prototype axes
    double Normal[3], U, S, Alpha, Thickness, Spike; };
struct FRootGlowSample { int32 Vertex; double Position[3], Normal[3], LocalZ; };
struct FCameraRow { const char* Camera; const char* State; double Eye[3], Forward[3], Up[3], HFovDeg, VFovDeg, Aspect; };

// Defaults from src/params.js (PORTING-H section 10, numeric and bool keys read by H).
inline constexpr double Throttle = 1.0000000000000000;
inline constexpr double ShipSpeedMs = 120.00000000000000;
inline constexpr double RiseRate = 2.2000000000000002;
inline constexpr double FallRate = 1.8000000000000000;
inline constexpr double RerollHz = 30.000000000000000;
inline constexpr double LengthFull = 5.5499999999999998;
inline constexpr double CentralLenMult = 1.3200000000000001;
inline constexpr double BurnerLenMult = 1.3999999999999999;
inline constexpr double BurnerFlareMult = 1.1599999999999999;
inline constexpr double FlareSlope = 0.31000000000000000;
inline constexpr double RootThick = 0.50000000000000000;
inline constexpr double MinTipThick = 0.058000000000000003;
inline constexpr double ShortFrac = 0.40000000000000002;
inline constexpr double MidFrac = 0.62000000000000000;
inline constexpr double SpikeBoost = 1.2800000000000000;
inline constexpr double ThickWhiteThresh = 0.37000000000000000;
inline constexpr double TeethAmp = 0.27000000000000002;
inline constexpr double EdgeSoftness = 0.20000000000000001;
inline constexpr double TailOpacity = 0.94999999999999996;
inline constexpr double Intensity = 1.1499999999999999;
inline constexpr double RootGlow = 0.80000000000000004;
inline constexpr double WashStrength = 0.47999999999999998;
inline constexpr double WashTint = 0.57999999999999996;
inline constexpr double NozzleGlowRadius = 1.6000000000000001;
inline constexpr double LowEndThrottle = 0.69999999999999996;
inline constexpr double FullThrottle = 1.0000000000000000;
inline constexpr double BurnerRampSec = 0.29999999999999999;
inline constexpr double WarpFadeSec = 0.50000000000000000;
inline constexpr double WarpCycleSec = 1.5000000000000000;
inline constexpr double WarpBandFreq = 0.84999999999999998;
inline constexpr double WarpUiSat = 0.59999999999999998;
inline constexpr bool Burner = false;
inline constexpr bool WarpChannel = false;
inline constexpr bool BurnerSparkles = true;

// Settled family colours (sRGB bytes, src/params.js).
inline constexpr FSrgb LowCore = { 0xB8, 0xEC, 0xFF };
inline constexpr FSrgb LowTeeth = { 0x73, 0xF3, 0xFF };
inline constexpr FSrgb LowDeep = { 0x66, 0xE0, 0xFF };
inline constexpr FSrgb FullCore = { 0xFF, 0xED, 0xB8 };
inline constexpr FSrgb FullTeeth = { 0xFF, 0xB9, 0x73 };
inline constexpr FSrgb FullDeep = { 0xF2, 0x9B, 0x61 };
inline constexpr FSrgb BurnCore = { 0xFF, 0xD9, 0xBA };
inline constexpr FSrgb BurnTeeth = { 0xFF, 0x8F, 0x73 };
inline constexpr FSrgb BurnDeep = { 0xEB, 0x71, 0x5E };

// Nozzle measurements (src/nozzle.js).
inline constexpr double NozzleCenterY = 1.4062500000000000;
inline constexpr double NozzleExitZ = -4.9600000000000000;
inline constexpr double NozzlePlateZ = -4.7000000000000002;
inline constexpr double InnerExitDiameter = 1.6499999999999999;
inline constexpr double OuterExitDiameter = 2.1200000000000001;
inline constexpr double PlateDiameter = 1.3700000000000001;
inline constexpr FSrgb ThrusterIdle = { 0x22, 0x60, 0x78 }; // src/ship.js

} // namespace SKKBExhaustGolden
