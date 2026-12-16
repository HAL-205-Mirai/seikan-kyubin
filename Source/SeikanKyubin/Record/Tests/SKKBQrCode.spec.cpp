#include "Misc/AutomationTest.h"

#if WITH_DEV_AUTOMATION_TESTS

#include "Engine/Texture2D.h"
#include "Record/SKKBQrCode.h"
#include "Record/SKKBRecordTypes.h"
#include "Record/Tests/SKKBRecordLogCapture.h"
#include "UObject/StrongObjectPtr.h"

THIRD_PARTY_INCLUDES_START
#include "Record/ThirdParty/qrcodegen/qrcodegen.h"
THIRD_PARTY_INCLUDES_END

// The runner uses -nullrhi, so no test reads pixels back from a texture: the pixels are checked through
// SKKBQrCode::BuildPixels, and the texture only for its properties.

namespace
{
	/** A card URL as the dev template builds it: 41 bytes, version 3 at level M. */
	const TCHAR* const RecordQrCardUrl = TEXT("https://play-dev.seikan-kyubin.top/Y8E6W7");

	/** 11 bytes: fits version 1 at level Q, so the library's boost raises level M to Q for it (checked in the test). */
	const TCHAR* const RecordQrBoostUrl = TEXT("https://a.b");

	/**
	 * An ASCII URL padded with lower case 'a' to 3000 bytes. Lower case is byte mode, which holds 2331 bytes at most
	 * (version 40, level M); 3000 digits or upper case letters would still fit in numeric or alphanumeric mode.
	 */
	FString RecordQrTooLongText()
	{
		const FString RecordPrefix(TEXT("https://play-dev.seikan-kyubin.top/"));
		return RecordPrefix + FString::ChrN(3000 - RecordPrefix.Len(), TEXT('a'));
	}

	/**
	 * The library's own encoding of Text, into two separate buffers, unpacked with qrcodegen_getModule(x, y) into
	 * OutDark[y * OutSize + x]. Level M, automatic mask, boost as asked.
	 */
	bool RecordQrEncodeWithLibrary(const FString& RecordText, bool bRecordBoost, TArray<bool>& OutRecordDark,
		int32& OutRecordSize)
	{
		const FTCHARToUTF8 RecordUtf8(*RecordText);
		uint8 RecordQr[qrcodegen_BUFFER_LEN_MAX];
		uint8 RecordTemp[qrcodegen_BUFFER_LEN_MAX];
		if (!qrcodegen_encodeText(RecordUtf8.Get(), RecordTemp, RecordQr, qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN,
				qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, bRecordBoost))
		{
			return false;
		}
		OutRecordSize = qrcodegen_getSize(RecordQr);
		OutRecordDark.Reset();
		for (int32 RecordY = 0; RecordY < OutRecordSize; ++RecordY)
		{
			for (int32 RecordX = 0; RecordX < OutRecordSize; ++RecordX)
			{
				OutRecordDark.Add(qrcodegen_getModule(RecordQr, RecordX, RecordY));
			}
		}
		return true;
	}

	/** How many modules differ between two grids of the same size; -1 when the sizes differ. */
	int32 RecordQrCountDifferences(const TArray<bool>& RecordFirst, const TArray<bool>& RecordSecond)
	{
		if (RecordFirst.Num() != RecordSecond.Num())
		{
			return -1;
		}
		int32 RecordDifferences = 0;
		for (int32 RecordIndex = 0; RecordIndex < RecordFirst.Num(); ++RecordIndex)
		{
			RecordDifferences += (RecordFirst[RecordIndex] != RecordSecond[RecordIndex]) ? 1 : 0;
		}
		return RecordDifferences;
	}

	/** True when the 7x7 block at (RecordX, RecordY) is a finder pattern: dark ring, light ring, dark 3x3 centre. */
	bool RecordQrIsFinder(const TArray<bool>& RecordDark, int32 RecordSize, int32 RecordX, int32 RecordY)
	{
		for (int32 RecordRow = 0; RecordRow < 7; ++RecordRow)
		{
			for (int32 RecordColumn = 0; RecordColumn < 7; ++RecordColumn)
			{
				const int32 RecordRing = FMath::Max(FMath::Abs(RecordColumn - 3), FMath::Abs(RecordRow - 3));
				const bool bRecordWantDark = RecordRing != 2;
				if (RecordDark[(RecordY + RecordRow) * RecordSize + RecordX + RecordColumn] != bRecordWantDark)
				{
					return false;
				}
			}
		}
		return true;
	}

	/**
	 * How many pixels do not match RecordDark with a quiet zone of RecordBorder: every dark module
	 * FColor(255,255,255,255), every light module and every pixel of the four border bands FColor(0,0,0,0).
	 * -1 when the pixel count is wrong.
	 */
	int32 RecordQrCountWrongPixels(const TArray<FColor>& RecordPixels, const TArray<bool>& RecordDark,
		int32 RecordSize, int32 RecordBorder)
	{
		const int32 RecordSide = RecordSize + 2 * RecordBorder;
		if (RecordPixels.Num() != RecordSide * RecordSide)
		{
			return -1;
		}
		int32 RecordWrong = 0;
		for (int32 RecordPixelY = 0; RecordPixelY < RecordSide; ++RecordPixelY)
		{
			for (int32 RecordPixelX = 0; RecordPixelX < RecordSide; ++RecordPixelX)
			{
				const int32 RecordModuleX = RecordPixelX - RecordBorder;
				const int32 RecordModuleY = RecordPixelY - RecordBorder;
				const bool bRecordInside = RecordModuleX >= 0 && RecordModuleX < RecordSize && RecordModuleY >= 0 &&
					RecordModuleY < RecordSize;
				const bool bRecordWantDark = bRecordInside && RecordDark[RecordModuleY * RecordSize + RecordModuleX];
				const FColor RecordWanted = bRecordWantDark ? FColor(255, 255, 255, 255) : FColor(0, 0, 0, 0);
				RecordWrong += (RecordPixels[RecordPixelY * RecordSide + RecordPixelX] == RecordWanted) ? 0 : 1;
			}
		}
		return RecordWrong;
	}
}

BEGIN_DEFINE_SPEC(FSKKBRecordQrCodeSpec, "SKKB.Record.QrCode",
	EAutomationTestFlags::EditorContext | EAutomationTestFlags::ProductFilter)
END_DEFINE_SPEC(FSKKBRecordQrCodeSpec)

void FSKKBRecordQrCodeSpec::Define()
{
	Describe("Encode", [this]()
	{
		It("encodes a card URL as version 3, 29 modules a side, module for module like the library", [this]()
		{
			TArray<bool> RecordDark;
			int32 RecordSize = 0;
			TestTrue(TEXT("the card URL encodes"), SKKBQrCode::Encode(RecordQrCardUrl, RecordDark, RecordSize));
			TestEqual(TEXT("29 modules a side"), RecordSize, 29);
			TestEqual(TEXT("one flag per module"), RecordDark.Num(), 29 * 29);

			// The library's answer for the same parameters, in two buffers of its own.
			TArray<bool> RecordLibraryDark;
			int32 RecordLibrarySize = 0;
			if (!TestTrue(TEXT("the library encodes the URL"),
					RecordQrEncodeWithLibrary(RecordQrCardUrl, true, RecordLibraryDark, RecordLibrarySize)))
			{
				return;
			}
			TestEqual(TEXT("the library's size"), RecordLibrarySize, 29);
			// Row-major, top-left origin: OutDark[y * Size + x] == qrcodegen_getModule(qr, x, y) for every module.
			TestEqual(TEXT("modules that differ from the library's"),
				RecordQrCountDifferences(RecordDark, RecordLibraryDark), 0);
			// A transposed grid must not pass: the fixture is not symmetric about its diagonal.
			TArray<bool> RecordTransposed;
			for (int32 RecordY = 0; RecordY < RecordLibrarySize; ++RecordY)
			{
				for (int32 RecordX = 0; RecordX < RecordLibrarySize; ++RecordX)
				{
					RecordTransposed.Add(RecordLibraryDark[RecordX * RecordLibrarySize + RecordY]);
				}
			}
			TestTrue(TEXT("the fixture is not its own transpose"),
				RecordQrCountDifferences(RecordLibraryDark, RecordTransposed) > 0);
		});

		It("raises the error correction level when the version allows it", [this]()
		{
			TArray<bool> RecordDark;
			int32 RecordSize = 0;
			TestTrue(TEXT("the short URL encodes"), SKKBQrCode::Encode(RecordQrBoostUrl, RecordDark, RecordSize));

			TArray<bool> RecordBoosted;
			TArray<bool> RecordPlain;
			int32 RecordBoostedSize = 0;
			int32 RecordPlainSize = 0;
			if (!TestTrue(TEXT("the library encodes with boost"),
					RecordQrEncodeWithLibrary(RecordQrBoostUrl, true, RecordBoosted, RecordBoostedSize)) ||
				!TestTrue(TEXT("the library encodes without boost"),
					RecordQrEncodeWithLibrary(RecordQrBoostUrl, false, RecordPlain, RecordPlainSize)))
			{
				return;
			}
			TestEqual(TEXT("boost keeps the size"), RecordBoostedSize, RecordPlainSize);
			// The fixture only means something if boost changes the grid; otherwise the next check could not tell.
			TestTrue(TEXT("boost changes the modules for this URL"),
				RecordQrCountDifferences(RecordBoosted, RecordPlain) > 0);
			TestEqual(TEXT("size"), RecordSize, RecordBoostedSize);
			TestEqual(TEXT("modules that differ from the boosted encoding"),
				RecordQrCountDifferences(RecordDark, RecordBoosted), 0);
		});

		It("puts a finder pattern in three corners", [this]()
		{
			TArray<bool> RecordDark;
			int32 RecordSize = 0;
			if (!TestTrue(TEXT("encodes"), SKKBQrCode::Encode(RecordQrCardUrl, RecordDark, RecordSize)) ||
				!TestEqual(TEXT("size"), RecordSize, 29))
			{
				return;
			}
			TestTrue(TEXT("top left"), RecordQrIsFinder(RecordDark, RecordSize, 0, 0));
			TestTrue(TEXT("top right"), RecordQrIsFinder(RecordDark, RecordSize, RecordSize - 7, 0));
			TestTrue(TEXT("bottom left"), RecordQrIsFinder(RecordDark, RecordSize, 0, RecordSize - 7));
			// The fourth corner has no finder pattern: a copy there would mean the grid is mirrored or tiled.
			TestFalse(TEXT("bottom right"), RecordQrIsFinder(RecordDark, RecordSize, RecordSize - 7, RecordSize - 7));
			// The always-dark module sits at (8, Size - 8); a flipped or transposed grid puts a light module there.
			TestTrue(TEXT("the always-dark module"), RecordDark[(RecordSize - 8) * RecordSize + 8]);
		});

		It("gives the same grid for the same text", [this]()
		{
			TArray<bool> RecordFirst;
			TArray<bool> RecordSecond;
			int32 RecordFirstSize = 0;
			int32 RecordSecondSize = 0;
			TestTrue(TEXT("first"), SKKBQrCode::Encode(RecordQrCardUrl, RecordFirst, RecordFirstSize));
			TestTrue(TEXT("second"), SKKBQrCode::Encode(RecordQrCardUrl, RecordSecond, RecordSecondSize));
			TestEqual(TEXT("same size"), RecordFirstSize, RecordSecondSize);
			TestTrue(TEXT("same modules"), RecordFirst == RecordSecond);
		});

		It("gives another grid for another text", [this]()
		{
			TArray<bool> RecordFirst;
			TArray<bool> RecordSecond;
			int32 RecordFirstSize = 0;
			int32 RecordSecondSize = 0;
			TestTrue(TEXT("first"), SKKBQrCode::Encode(TEXT("https://play-dev.seikan-kyubin.top/Y8E6W7"), RecordFirst, RecordFirstSize));
			TestTrue(TEXT("second"), SKKBQrCode::Encode(TEXT("https://play-dev.seikan-kyubin.top/X2A3B4"), RecordSecond, RecordSecondSize));
			TestEqual(TEXT("the same length keeps the size"), RecordFirstSize, RecordSecondSize);
			TestTrue(TEXT("different modules"), RecordFirst != RecordSecond);
		});

		It("fails for empty text, clears the outputs and logs nothing", [this]()
		{
			FSKKBRecordLogCapture RecordCapture;
			TArray<bool> RecordDark;
			RecordDark.Add(true);
			int32 RecordSize = 77;
			TestFalse(TEXT("empty text"), SKKBQrCode::Encode(FString(), RecordDark, RecordSize));
			TestEqual(TEXT("no modules"), RecordDark.Num(), 0);
			TestEqual(TEXT("size 0"), RecordSize, 0);
			// The empty fragment matches every captured line (the next test proves it), so this is "no line at all".
			TestEqual(TEXT("no warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("")), 0);
			TestEqual(TEXT("no error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("")), 0);
		});

		It("counts every captured line for an empty log fragment", [this]()
		{
			// Control for the silence checks: if the empty fragment matched nothing they would pass for any code.
			AddExpectedErrorPlain(TEXT("empty-fragment-probe"), EAutomationExpectedErrorFlags::Contains, 1);
			FSKKBRecordLogCapture RecordCapture;
			UE_LOG(LogSKKBRecord, Warning, TEXT("empty-fragment-probe"));
			TestEqual(TEXT("the warning is counted"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("")), 1);
			TestEqual(TEXT("it is not an error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("")), 0);
		});

		It("fails for text that does not fit and clears the outputs", [this]()
		{
			const FString RecordLong = RecordQrTooLongText();
			TestEqual(TEXT("the fixture is 3000 bytes"), FTCHARToUTF8(*RecordLong).Length(), 3000);

			TArray<bool> RecordDark;
			RecordDark.Add(true);
			int32 RecordSize = 77;
			TestFalse(TEXT("3000 bytes"), SKKBQrCode::Encode(RecordLong, RecordDark, RecordSize));
			TestEqual(TEXT("no modules"), RecordDark.Num(), 0);
			TestEqual(TEXT("size 0"), RecordSize, 0);

			TArray<bool> RecordLibraryDark;
			int32 RecordLibrarySize = 0;
			TestFalse(TEXT("the library refuses the fixture too"),
				RecordQrEncodeWithLibrary(RecordLong, true, RecordLibraryDark, RecordLibrarySize));
		});

		It("measures UTF-8 bytes, not characters", [this]()
		{
			// 800 characters of three bytes each are 2400 bytes: more than version 40 holds at level M.
			TArray<bool> RecordDark;
			int32 RecordSize = 0;
			const FString RecordWide = FString::ChrN(800, TCHAR(0x3042));
			TestFalse(TEXT("800 hiragana do not fit"), SKKBQrCode::Encode(RecordWide, RecordDark, RecordSize));
			TestTrue(TEXT("100 hiragana fit"),
				SKKBQrCode::Encode(FString::ChrN(100, TCHAR(0x3042)), RecordDark, RecordSize));
			TestTrue(TEXT("a bigger version"), RecordSize > 29);
		});
	});

	Describe("BuildPixels", [this]()
	{
		It("puts module (x, y) at pixel (4 + x, 4 + y) and leaves the rest transparent", [this]()
		{
			TArray<bool> RecordDark;
			int32 RecordSize = 0;
			if (!TestTrue(TEXT("encodes"), SKKBQrCode::Encode(RecordQrCardUrl, RecordDark, RecordSize)))
			{
				return;
			}
			TArray<FColor> RecordPixels;
			if (!TestTrue(TEXT("builds"), SKKBQrCode::BuildPixels(RecordDark, RecordSize, 4, RecordPixels)) ||
				!TestEqual(TEXT("37 x 37 pixels"), RecordPixels.Num(), 37 * 37))
			{
				return;
			}
			TestEqual(TEXT("pixel (0,0) is fully transparent"), int32(RecordPixels[0].A), 0);
			TestTrue(TEXT("pixel (0,0) is FColor(0,0,0,0)"), RecordPixels[0] == FColor(0, 0, 0, 0));
			// The first finder module sits at module (0,0), pixel (4,4).
			TestTrue(TEXT("pixel (4,4) is opaque white"), RecordPixels[4 * 37 + 4] == FColor(255, 255, 255, 255));
			// The always-dark module (8, Size - 8) = (8, 21) is pixel (12, 25); a mirrored or transposed grid fails here.
			TestTrue(TEXT("pixel (12,25) is opaque white"), RecordPixels[25 * 37 + 12] == FColor(255, 255, 255, 255));

			// Every dark module opaque white; every light module and every pixel of the four border bands alpha 0.
			TestEqual(TEXT("pixels that do not match their module"),
				RecordQrCountWrongPixels(RecordPixels, RecordDark, RecordSize, 4), 0);
		});

		It("takes the quiet zone width from Border", [this]()
		{
			TArray<bool> RecordDark;
			int32 RecordSize = 0;
			if (!TestTrue(TEXT("encodes"), SKKBQrCode::Encode(RecordQrCardUrl, RecordDark, RecordSize)))
			{
				return;
			}
			TArray<FColor> RecordNoBorder;
			TestTrue(TEXT("border 0 builds"), SKKBQrCode::BuildPixels(RecordDark, RecordSize, 0, RecordNoBorder));
			TestEqual(TEXT("29 x 29 pixels"), RecordNoBorder.Num(), 29 * 29);
			TestEqual(TEXT("border 0: pixels that do not match their module"),
				RecordQrCountWrongPixels(RecordNoBorder, RecordDark, RecordSize, 0), 0);

			TArray<FColor> RecordWide;
			TestTrue(TEXT("border 10 builds"), SKKBQrCode::BuildPixels(RecordDark, RecordSize, 10, RecordWide));
			TestEqual(TEXT("49 x 49 pixels"), RecordWide.Num(), 49 * 49);
			TestEqual(TEXT("border 10: pixels that do not match their module"),
				RecordQrCountWrongPixels(RecordWide, RecordDark, RecordSize, 10), 0);
		});

		It("accepts a quiet zone wider than 16 modules", [this]()
		{
			TArray<bool> RecordDark;
			int32 RecordSize = 0;
			if (!TestTrue(TEXT("encodes"), SKKBQrCode::Encode(RecordQrCardUrl, RecordDark, RecordSize)))
			{
				return;
			}
			// A 29 module grid with a border of 17 is 63 pixels a side: well inside the 16384 limit.
			for (const int32 RecordBorder : {17, 100})
			{
				const int32 RecordSide = RecordSize + 2 * RecordBorder;
				TArray<FColor> RecordPixels;
				TestTrue(*FString::Printf(TEXT("border %d builds"), RecordBorder),
					SKKBQrCode::BuildPixels(RecordDark, RecordSize, RecordBorder, RecordPixels));
				TestEqual(*FString::Printf(TEXT("border %d pixel count"), RecordBorder), RecordPixels.Num(),
					RecordSide * RecordSide);
				TestEqual(*FString::Printf(TEXT("border %d: pixels that do not match their module"), RecordBorder),
					RecordQrCountWrongPixels(RecordPixels, RecordDark, RecordSize, RecordBorder), 0);
			}
		});

		It("builds the largest QR code", [this]()
		{
			// Version 40 is 177 modules a side; 185 pixels with the default border.
			TArray<bool> RecordDark;
			RecordDark.Init(true, 177 * 177);
			TArray<FColor> RecordPixels;
			TestTrue(TEXT("builds"), SKKBQrCode::BuildPixels(RecordDark, 177, 4, RecordPixels));
			TestEqual(TEXT("185 x 185 pixels"), RecordPixels.Num(), 185 * 185);
		});

		It("fails for a grid that does not match its size and clears the output", [this]()
		{
			TArray<FColor> RecordPixels;
			RecordPixels.Add(FColor::White);
			TArray<bool> RecordDark;
			RecordDark.Init(true, 28 * 28);
			TestFalse(TEXT("28x28 grid, size 29"), SKKBQrCode::BuildPixels(RecordDark, 29, 4, RecordPixels));
			TestEqual(TEXT("output cleared"), RecordPixels.Num(), 0);
			TestFalse(TEXT("one flag short"),
				SKKBQrCode::BuildPixels(TArray<bool>(RecordDark.GetData(), 28 * 28 - 1), 28, 4, RecordPixels));
			RecordDark.Init(true, 29 * 29 + 1);
			TestFalse(TEXT("one flag too many"), SKKBQrCode::BuildPixels(RecordDark, 29, 4, RecordPixels));
			TestFalse(TEXT("empty grid, size 5"), SKKBQrCode::BuildPixels(TArray<bool>(), 5, 4, RecordPixels));
			TestEqual(TEXT("output still empty"), RecordPixels.Num(), 0);
		});

		It("fails for a size or border out of range and clears the output", [this]()
		{
			TArray<FColor> RecordPixels;
			RecordPixels.Add(FColor::White);
			TArray<bool> RecordDark;
			RecordDark.Init(true, 29 * 29);
			TestFalse(TEXT("zero size"), SKKBQrCode::BuildPixels(TArray<bool>(), 0, 4, RecordPixels));
			TestEqual(TEXT("output cleared"), RecordPixels.Num(), 0);
			TestFalse(TEXT("negative size"), SKKBQrCode::BuildPixels(RecordDark, -29, 4, RecordPixels));
			TestFalse(TEXT("negative border"), SKKBQrCode::BuildPixels(RecordDark, 29, -1, RecordPixels));
			TestFalse(TEXT("very negative border"), SKKBQrCode::BuildPixels(RecordDark, 29, MIN_int32, RecordPixels));
			// 29 + 2 * 8178 = 16385, one over the largest side; rejected before any pixel is allocated.
			TestFalse(TEXT("side one over the limit"), SKKBQrCode::BuildPixels(RecordDark, 29, 8178, RecordPixels));
			TestFalse(TEXT("huge border"), SKKBQrCode::BuildPixels(RecordDark, 29, MAX_int32, RecordPixels));

			TArray<bool> RecordTooBig;
			RecordTooBig.Init(true, 178 * 178);
			TestFalse(TEXT("178 modules a side"), SKKBQrCode::BuildPixels(RecordTooBig, 178, 4, RecordPixels));

			// 65536 * 65536 wraps to 0 in 32 bits, which equals the length of an empty grid.
			TestFalse(TEXT("size 65536 on an empty grid"), SKKBQrCode::BuildPixels(TArray<bool>(), 65536, 4, RecordPixels));
			// (2^31 - 29)^2 wraps to 841 = 29 * 29 in 32 bits, which equals the length of RecordDark.
			TestFalse(TEXT("size 2^31 - 29 on a 29x29 grid"),
				SKKBQrCode::BuildPixels(RecordDark, MAX_int32 - 28, 4, RecordPixels));
			TestFalse(TEXT("largest size"), SKKBQrCode::BuildPixels(TArray<bool>(), MAX_int32, 4, RecordPixels));
			TestEqual(TEXT("output still empty"), RecordPixels.Num(), 0);
		});
	});

	Describe("MakeTexture", [this]()
	{
		It("makes a nearest-filtered sRGB texture of the pixels", [this]()
		{
			TArray<bool> RecordDark;
			int32 RecordSize = 0;
			if (!TestTrue(TEXT("encodes"), SKKBQrCode::Encode(RecordQrCardUrl, RecordDark, RecordSize)))
			{
				return;
			}
			const TStrongObjectPtr<UTexture2D> RecordTexture(SKKBQrCode::MakeTexture(RecordDark, RecordSize));
			if (!TestNotNull(TEXT("texture"), RecordTexture.Get()))
			{
				return;
			}
			TestEqual(TEXT("width"), RecordTexture->GetSizeX(), 37);
			TestEqual(TEXT("height"), RecordTexture->GetSizeY(), 37);
			TestEqual(TEXT("pixel format"), int32(RecordTexture->GetPixelFormat()), int32(PF_B8G8R8A8));
			TestEqual(TEXT("filter"), int32(RecordTexture->Filter.GetValue()), int32(TF_Nearest));
			TestTrue(TEXT("sRGB"), RecordTexture->SRGB != 0);
		});

		It("takes the texture size from Border", [this]()
		{
			TArray<bool> RecordDark;
			int32 RecordSize = 0;
			if (!TestTrue(TEXT("encodes"), SKKBQrCode::Encode(RecordQrCardUrl, RecordDark, RecordSize)))
			{
				return;
			}
			const TStrongObjectPtr<UTexture2D> RecordNoBorder(SKKBQrCode::MakeTexture(RecordDark, RecordSize, 0));
			if (TestNotNull(TEXT("no border"), RecordNoBorder.Get()))
			{
				TestEqual(TEXT("29 pixels wide"), RecordNoBorder->GetSizeX(), 29);
				TestEqual(TEXT("29 pixels high"), RecordNoBorder->GetSizeY(), 29);
			}
			const TStrongObjectPtr<UTexture2D> RecordWide(SKKBQrCode::MakeTexture(RecordDark, RecordSize, 10));
			if (TestNotNull(TEXT("wide border"), RecordWide.Get()))
			{
				TestEqual(TEXT("49 pixels wide"), RecordWide->GetSizeX(), 49);
			}
			const TStrongObjectPtr<UTexture2D> RecordWider(SKKBQrCode::MakeTexture(RecordDark, RecordSize, 17));
			if (TestNotNull(TEXT("border 17"), RecordWider.Get()))
			{
				TestEqual(TEXT("63 pixels wide"), RecordWider->GetSizeX(), 63);
				TestEqual(TEXT("63 pixels high"), RecordWider->GetSizeY(), 63);
			}
		});

		It("makes the largest QR code", [this]()
		{
			TArray<bool> RecordDark;
			RecordDark.Init(true, 177 * 177);
			const TStrongObjectPtr<UTexture2D> RecordTexture(SKKBQrCode::MakeTexture(RecordDark, 177));
			if (TestNotNull(TEXT("texture"), RecordTexture.Get()))
			{
				TestEqual(TEXT("185 pixels wide"), RecordTexture->GetSizeX(), 185);
			}
		});

		It("returns null for a grid that does not match its size", [this]()
		{
			TArray<bool> RecordDark;
			RecordDark.Init(true, 28 * 28);
			TestNull(TEXT("28x28 grid, size 29"), SKKBQrCode::MakeTexture(RecordDark, 29));
			TestNull(TEXT("one flag short"), SKKBQrCode::MakeTexture(TArray<bool>(RecordDark.GetData(), 28 * 28 - 1), 28));
			RecordDark.Init(true, 29 * 29 + 1);
			TestNull(TEXT("one flag too many"), SKKBQrCode::MakeTexture(RecordDark, 29));
			TestNull(TEXT("empty grid, size 5"), SKKBQrCode::MakeTexture(TArray<bool>(), 5));
		});

		It("returns null for a size or border out of range", [this]()
		{
			TArray<bool> RecordDark;
			RecordDark.Init(true, 29 * 29);
			TestNull(TEXT("zero size"), SKKBQrCode::MakeTexture(TArray<bool>(), 0));
			TestNull(TEXT("negative size"), SKKBQrCode::MakeTexture(RecordDark, -29));
			TestNull(TEXT("negative border"), SKKBQrCode::MakeTexture(RecordDark, 29, -1));
			TestNull(TEXT("very negative border"), SKKBQrCode::MakeTexture(RecordDark, 29, MIN_int32));
			// 29 + 2 * 8178 = 16385, one over the largest side; rejected before any pixel is allocated.
			TestNull(TEXT("side one over the limit"), SKKBQrCode::MakeTexture(RecordDark, 29, 8178));
			TestNull(TEXT("huge border"), SKKBQrCode::MakeTexture(RecordDark, 29, MAX_int32));

			TArray<bool> RecordTooBig;
			RecordTooBig.Init(true, 178 * 178);
			TestNull(TEXT("178 modules a side"), SKKBQrCode::MakeTexture(RecordTooBig, 178));

			// 65536 * 65536 wraps to 0 in 32 bits, which equals the length of an empty grid.
			TestNull(TEXT("size 65536 on an empty grid"), SKKBQrCode::MakeTexture(TArray<bool>(), 65536));
			// (2^31 - 29)^2 wraps to 841 = 29 * 29 in 32 bits, which equals the length of RecordDark.
			TestNull(TEXT("size 2^31 - 29 on a 29x29 grid"), SKKBQrCode::MakeTexture(RecordDark, MAX_int32 - 28));
			TestNull(TEXT("largest size"), SKKBQrCode::MakeTexture(TArray<bool>(), MAX_int32));
		});
	});

	Describe("MakeTextureForText", [this]()
	{
		It("makes the texture for a card URL without logging", [this]()
		{
			FSKKBRecordLogCapture RecordCapture;
			const TStrongObjectPtr<UTexture2D> RecordTexture(SKKBQrCode::MakeTextureForText(RecordQrCardUrl));
			if (TestNotNull(TEXT("texture"), RecordTexture.Get()))
			{
				TestEqual(TEXT("width"), RecordTexture->GetSizeX(), 37);
				TestEqual(TEXT("height"), RecordTexture->GetSizeY(), 37);
			}
			TestEqual(TEXT("no warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("")), 0);
			TestEqual(TEXT("no error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("")), 0);
		});

		It("returns null and logs one warning for text that does not fit", [this]()
		{
			// The declaration cannot tell a Warning from an Error; the capture asserts the real level.
			AddExpectedErrorPlain(TEXT("QR code"), EAutomationExpectedErrorFlags::Contains, 1);
			FSKKBRecordLogCapture RecordCapture;
			UTexture2D* const RecordTexture = SKKBQrCode::MakeTextureForText(RecordQrTooLongText());
			TestNull(TEXT("no texture"), RecordTexture);
			TestEqual(TEXT("one warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("QR code")), 1);
			TestEqual(TEXT("no error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("QR code")), 0);
		});

		It("returns null without a log for empty text", [this]()
		{
			FSKKBRecordLogCapture RecordCapture;
			UTexture2D* const RecordTexture = SKKBQrCode::MakeTextureForText(FString());
			TestNull(TEXT("no texture"), RecordTexture);
			TestEqual(TEXT("no warning"), RecordCapture.Count(ELogVerbosity::Warning, TEXT("")), 0);
			TestEqual(TEXT("no error"), RecordCapture.Count(ELogVerbosity::Error, TEXT("")), 0);
		});
	});
}

#endif
