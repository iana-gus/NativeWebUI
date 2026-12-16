// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#pragma once

#include "CoreMinimal.h"

/** The benchmark is left out of Shipping builds, like the inspector. */
#define WITH_NATIVEWEBUI_BENCHMARK (!UE_BUILD_SHIPPING)

#if WITH_NATIVEWEBUI_BENCHMARK

/** One scene's results. Times are in milliseconds. See docs/performance.md. */
struct FNativeWebUIBenchmarkResult
{
	FString Scene;
	FString Description;
	FIntPoint Size = FIntPoint::ZeroValue;
	int32 NumFrames = 0;
	/** Game thread time to load the document, run its scripts and draw it for the first time. */
	double StartTime = 0.0;
	/** Game thread time per frame: setting the scene's values, updating the document and painting it. */
	double GameMedian = 0.0;
	double Game99th = 0.0;
	double UpdateMedian = 0.0;
	double PaintMedian = 0.0;
	/** Render thread time per frame, on average. */
	double RenderThreadMean = 0.0;
	/** How many of the frames recorded the document again. */
	int32 NumRecordings = 0;
	/** False if the scene's values did not reach the document, so the timings are not meaningful. */
	bool bWorks = true;
};

namespace NativeWebUIBenchmark
{
	TArray<FString> GetScenes();

	/**
	 * Loads a scene into a widget drawn offscreen at Size, draws NumWarmUpFrames frames, then measures NumFrames frames. Each frame
	 * waits for the render thread, so its work is counted in the frame that caused it. Returns nothing for an unknown scene.
	 */
	TOptional<FNativeWebUIBenchmarkResult> Run(const FString& Scene, int32 NumFrames, int32 NumWarmUpFrames = 30,
		FIntPoint Size = FIntPoint(1920, 1080));

	/** Writes results with a description of this computer to Saved/NativeWebUI/Benchmarks, and returns the file's path. */
	FString Save(TConstArrayView<FNativeWebUIBenchmarkResult> Results);
}

#endif
