#include "Record/SKKBQrCode.h"

#include "Engine/Texture2D.h"
#include "Record/SKKBRecordTypes.h"
#include "RHIGlobals.h"

// Only the header of the vendored encoder is included here: its implementation (qrcodegen.c) is compiled once by
// UBT as a separate C file, and the header already has extern "C".
THIRD_PARTY_INCLUDES_START
#include "Record/ThirdParty/qrcodegen/qrcodegen.h"
THIRD_PARTY_INCLUDES_END

namespace
{
	/** Modules per side of the largest QR code, version 40. */
	constexpr int32 RecordQrMaxSize = qrcodegen_VERSION_MAX * 4 + 17;

	/** The largest side of the pixel grid: the largest 2D texture dimension of the RHIs. */
	constexpr int64 RecordQrMaxSide = 16384;
	static_assert(RecordQrMaxSide * RecordQrMaxSide * int64(sizeof(FColor)) <= int64(MAX_int32),
		"the largest pixel array must fit a 32 bit byte count");

	/**
	 * The side Size + 2*Border of the pixel grid, or 0 when Size, Border or the grid length RecordGridCount is out of
	 * range. Everything is computed in 64 bit and the result is narrowed only after it is known to be at most
	 * RecordQrMaxSide, so no input wraps.
	 */
	int32 RecordQrCheckedSide(int64 RecordGridCount, int32 RecordSize, int32 RecordBorder)
	{
		if (RecordSize <= 0 || RecordSize > RecordQrMaxSize || RecordBorder < 0)
		{
			return 0;
		}
		if (RecordGridCount != int64(RecordSize) * int64(RecordSize))
		{
			return 0;
		}
		const int64 RecordSide = int64(RecordSize) + 2 * int64(RecordBorder);
		return (RecordSide <= RecordQrMaxSide) ? int32(RecordSide) : 0;
	}
}

bool SKKBQrCode::Encode(const FString& Text, TArray<bool>& OutDark, int32& OutSize)
{
	OutDark.Reset();
	OutSize = 0;

	// The library takes empty text as zero segments and returns a valid version 1 symbol; a card must not show one.
	if (Text.IsEmpty())
	{
		return false;
	}

	const FTCHARToUTF8 RecordUtf8(*Text);
	uint8 RecordQr[qrcodegen_BUFFER_LEN_MAX];
	uint8 RecordTemp[qrcodegen_BUFFER_LEN_MAX];
	if (!qrcodegen_encodeText(RecordUtf8.Get(), RecordTemp, RecordQr, qrcodegen_Ecc_MEDIUM, qrcodegen_VERSION_MIN,
			qrcodegen_VERSION_MAX, qrcodegen_Mask_AUTO, true))
	{
		return false;
	}

	// Only after a successful encode: the buffer holds nothing meaningful otherwise.
	const int32 RecordSize = qrcodegen_getSize(RecordQr);
	if (RecordSize <= 0 || RecordSize > RecordQrMaxSize)
	{
		return false;
	}

	OutDark.SetNumUninitialized(RecordSize * RecordSize);
	for (int32 RecordY = 0; RecordY < RecordSize; ++RecordY)
	{
		for (int32 RecordX = 0; RecordX < RecordSize; ++RecordX)
		{
			OutDark[RecordY * RecordSize + RecordX] = qrcodegen_getModule(RecordQr, RecordX, RecordY);
		}
	}
	OutSize = RecordSize;
	return true;
}

bool SKKBQrCode::BuildPixels(const TArray<bool>& Dark, int32 Size, int32 Border, TArray<FColor>& OutPixels)
{
	OutPixels.Reset();
	const int32 RecordSide = RecordQrCheckedSide(Dark.Num(), Size, Border);
	if (RecordSide == 0)
	{
		return false;
	}

	const FColor RecordLight(0, 0, 0, 0);
	const FColor RecordDarkColor(255, 255, 255, 255);
	OutPixels.Init(RecordLight, RecordSide * RecordSide);
	for (int32 RecordY = 0; RecordY < Size; ++RecordY)
	{
		for (int32 RecordX = 0; RecordX < Size; ++RecordX)
		{
			if (Dark[RecordY * Size + RecordX])
			{
				OutPixels[(Border + RecordY) * RecordSide + Border + RecordX] = RecordDarkColor;
			}
		}
	}
	return true;
}

UTexture2D* SKKBQrCode::MakeTexture(const TArray<bool>& Dark, int32 Size, int32 Border)
{
	// The checked side first: a side this RHI cannot make a texture of must not cost the pixel array.
	const int32 RecordSide = RecordQrCheckedSide(Dark.Num(), Size, Border);
	if (RecordSide == 0 || int64(RecordSide) > int64(GetMax2DTextureDimension()))
	{
		return nullptr;
	}
	TArray<FColor> RecordPixels;
	if (!BuildPixels(Dark, Size, Border, RecordPixels))
	{
		return nullptr;
	}

	UTexture2D* const RecordTexture = UTexture2D::CreateTransient(RecordSide, RecordSide, PF_B8G8R8A8);
	if (RecordTexture == nullptr)
	{
		return nullptr;
	}
	RecordTexture->SRGB = true;
	RecordTexture->Filter = TF_Nearest;
	RecordTexture->AddressX = TA_Clamp;
	RecordTexture->AddressY = TA_Clamp;
	RecordTexture->NeverStream = true;

	FTexturePlatformData* const RecordPlatformData = RecordTexture->GetPlatformData();
	if (RecordPlatformData == nullptr || RecordPlatformData->Mips.Num() == 0)
	{
		return nullptr;
	}
	FByteBulkData& RecordBulk = RecordPlatformData->Mips[0].BulkData;
	const int64 RecordBytes = int64(RecordPixels.Num()) * int64(sizeof(FColor));
	if (RecordBulk.GetBulkDataSize() != RecordBytes)
	{
		return nullptr;
	}
	void* const RecordData = RecordBulk.Lock(LOCK_READ_WRITE);
	if (RecordData == nullptr)
	{
		RecordBulk.Unlock();
		return nullptr;
	}
	FMemory::Memcpy(RecordData, RecordPixels.GetData(), RecordBytes);
	RecordBulk.Unlock();
	RecordTexture->UpdateResource();
	return RecordTexture;
}

UTexture2D* SKKBQrCode::MakeTextureForText(const FString& Text)
{
	// Empty text is a normal "no URL" case for the caller: no texture, no log.
	if (Text.IsEmpty())
	{
		return nullptr;
	}

	TArray<bool> RecordDark;
	int32 RecordSize = 0;
	if (!Encode(Text, RecordDark, RecordSize))
	{
		UE_LOG(LogSKKBRecord, Warning, TEXT("Cannot make a QR code: the text does not fit (%d characters)."), Text.Len());
		return nullptr;
	}
	return MakeTexture(RecordDark, RecordSize);
}
