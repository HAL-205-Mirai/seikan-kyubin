#pragma once

#include "CoreMinimal.h"

class UTexture2D;

/**
 * QR codes for the result card: the vendored nayuki encoder (Record/ThirdParty/qrcodegen, C version v1.8.0) behind a
 * small Unreal API. The encoder is the C version on purpose: the C++ version throws, and Unreal builds without
 * exceptions.
 */
namespace SKKBQrCode
{
	/**
	 * Encodes Text (UTF-8) at error correction level M, with the smallest version that fits, an automatic mask and
	 * a raised error correction level when it costs no space. False for empty text or text that does not fit
	 * (more than 2331 bytes of arbitrary text); OutDark is then empty and OutSize is 0.
	 * OutSize = modules per side. OutDark is row-major with the top-left origin, OutDark[Y * OutSize + X], true =
	 * dark module, without a quiet zone.
	 */
	SEIKANKYUBIN_API bool Encode(const FString& Text, TArray<bool>& OutDark, int32& OutSize);

	/**
	 * The pixels MakeTexture puts in its texture, as a pure function: (Size + 2*Border)^2 entries, row-major, row 0 at
	 * the top; the pixel at (Border + X, Border + Y) is module (X, Y). Dark module = FColor(255, 255, 255, 255);
	 * light module and the quiet zone (Border pixels on every side) = FColor(0, 0, 0, 0).
	 * Supported: 1 <= Size <= 177 (the largest QR code), Border >= 0, Dark.Num() == Size * Size, and a side
	 * Size + 2*Border of at most 16384 (the largest 2D texture dimension of the RHIs; a side that big is a 1 GiB array).
	 * All of it is checked in 64 bit, so no input wraps. Anything else returns false and leaves OutPixels empty.
	 */
	SEIKANKYUBIN_API bool BuildPixels(const TArray<bool>& Dark, int32 Size, int32 Border, TArray<FColor>& OutPixels);

	/**
	 * Transient texture of the BuildPixels pixels: (Size + 2*Border)^2 pixels, one pixel per module, PF_B8G8R8A8,
	 * sRGB, TF_Nearest, clamped. Null where BuildPixels fails (Size <= 0, Border < 0, Dark.Num() != Size*Size, or a
	 * size or side over the supported range) and where the side is over this RHI's largest 2D texture dimension.
	 * The texture is not rooted: the caller keeps it alive (a UPROPERTY, or a strong pointer).
	 */
	SEIKANKYUBIN_API UTexture2D* MakeTexture(const TArray<bool>& Dark, int32 Size, int32 Border = 4);

	/**
	 * Encode + MakeTexture. Null for empty text, without a log. Null for text that does not fit, with one Warning
	 * (LogSKKBRecord).
	 */
	SEIKANKYUBIN_API UTexture2D* MakeTextureForText(const FString& Text);
}
