// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIBenchmark.h"

#if WITH_NATIVEWEBUI_BENCHMARK

#include "Dom/JsonObject.h"
#include "Dom/JsonValue.h"
#include "Engine/TextureRenderTarget2D.h"
#include "HAL/IConsoleManager.h"
#include "Misc/App.h"
#include "Misc/DateTime.h"
#include "Misc/EngineVersion.h"
#include "Misc/FileHelper.h"
#include "Misc/Paths.h"
#include "NativeWebUIRenderer.h"
#include "NativeWebUIRuntime.h"
#include "RenderingThread.h"
#include "Serialization/JsonSerializer.h"
#include "SNativeWebUI.h"
#include "Slate/WidgetRenderer.h"
#include "UObject/StrongObjectPtr.h"

namespace
{
	constexpr int32 NumRows = 50;

	/** Values a scene changes every frame, starting from v0. */
	double GetValue(int32 Index, int32 Frame)
	{
		return 50.0 + 40.0 * FMath::Sin(Frame * 0.1 + Index);
	}

	void SetNumber(SNativeWebUI& Widget, const FString& Name, double Value)
	{
		Widget.SetValue(Name, MakeShared<FJsonValueNumber>(Value));
	}

	FString MakeDocument(const FString& Body, const FString& Head = FString())
	{
		return FString::Printf(TEXT("<rml><head><link type=\"text/rcss\" href=\"/NativeWebUI/Benchmark/Benchmark.rcss\"/>%s</head><body>%s</body></rml>"),
			*Head, *Body);
	}

	struct FBenchmarkScene
	{
		const TCHAR* Name;
		const TCHAR* Description;
		TFunction<FString()> MakeMarkup;
		/** Sets values before the document loads. */
		TFunction<void(SNativeWebUI&)> SetUp;
		/** Changes the scene before each frame. */
		TFunction<void(SNativeWebUI&, int32 Frame)> Change;
		/** Returns false if the scene did not show what it was given. Called after a frame that set v0 to 42.5. */
		TFunction<bool(const SNativeWebUI&)> Check;
	};

	FString MakeRows()
	{
		FString Rows;
		for (int32 Index = 0; Index < NumRows; ++Index)
		{
			Rows += FString::Printf(TEXT("<div class=\"row\"><span class=\"label\">Value %d</span><span class=\"number\" id=\"n%d\">{{ v%d | format(1) }}</span>")
				TEXT("<div class=\"bar\" data-style-width=\"v%d * 2 + 'dp'\"/></div>"), Index, Index, Index, Index);
		}
		return MakeDocument(Rows);
	}

	FString MakeReact()
	{
		return MakeDocument(TEXT("<div id=\"app\"/>"), TEXT("<script src=\"/NativeWebUI/Benchmark/Values.js\"/>"));
	}

	void SetRows(SNativeWebUI& Widget)
	{
		for (int32 Index = 0; Index < NumRows; ++Index)
		{
			SetNumber(Widget, FString::Printf(TEXT("v%d"), Index), GetValue(Index, 0));
		}
	}

	TFunction<void(SNativeWebUI&, int32)> ChangeRows(int32 NumChanging)
	{
		return [NumChanging](SNativeWebUI& Widget, int32 Frame)
		{
			for (int32 Index = 0; Index < NumChanging; ++Index)
			{
				SetNumber(Widget, FString::Printf(TEXT("v%d"), Index), GetValue(Index, Frame));
			}
		};
	}

	bool CheckRows(const SNativeWebUI& Widget)
	{
		return Widget.GetElementMarkup(TEXT("n0")) == TEXT("42.5");
	}

	const TArray<FBenchmarkScene>& GetSceneList()
	{
		static const TArray<FBenchmarkScene> Scenes = {
			{
				TEXT("static"), TEXT("A HUD of 20 panels and about 750 elements that does not change"),
				[] {
					FString Panels;
					for (int32 Panel = 0; Panel < 20; ++Panel)
					{
						Panels += TEXT("<div class=\"panel\">");
						for (int32 Item = 0; Item < 12; ++Item)
						{
							Panels += FString::Printf(TEXT("<div class=\"item\"><span class=\"name\">Item %d</span><span class=\"count\">x%d</span></div>"),
								Panel * 12 + Item, Item + 1);
						}
						Panels += TEXT("</div>");
					}
					return MakeDocument(Panels);
				},
				[](SNativeWebUI&) {}, [](SNativeWebUI&, int32) {}, nullptr
			},
			{ TEXT("markup-2"), TEXT("50 rows of a number and a bar in markup with {{value}}; 2 values change every frame"),
				&MakeRows, &SetRows, ChangeRows(2), &CheckRows },
			{ TEXT("markup-50"), TEXT("50 rows of a number and a bar in markup with {{value}}; all 50 values change every frame"),
				&MakeRows, &SetRows, ChangeRows(NumRows), &CheckRows },
			{ TEXT("react-2"), TEXT("The same 50 rows in React with useValue; 2 values change every frame"),
				&MakeReact, &SetRows, ChangeRows(2), &CheckRows },
			{ TEXT("react-50"), TEXT("The same 50 rows in React with useValue; all 50 values change every frame"),
				&MakeReact, &SetRows, ChangeRows(NumRows), &CheckRows },
			{
				TEXT("list"), TEXT("A scrolling list of 1,000 rows made with data-for that does not change"),
				[] {
					return MakeDocument(TEXT("<div id=\"list\"><div class=\"row\" data-for=\"item : items\"><span class=\"label\">{{item.name}}</span>")
						TEXT("<span class=\"number\">{{item.count}}</span></div></div>"));
				},
				[](SNativeWebUI& Widget) {
					TArray<TSharedPtr<FJsonValue>> Items;
					for (int32 Index = 0; Index < 1000; ++Index)
					{
						TSharedRef<FJsonObject> Item = MakeShared<FJsonObject>();
						Item->SetStringField(TEXT("name"), FString::Printf(TEXT("Item %d"), Index));
						Item->SetNumberField(TEXT("count"), Index % 99 + 1);
						Items.Add(MakeShared<FJsonValueObject>(Item));
					}
					Widget.SetValue(TEXT("items"), MakeShared<FJsonValueArray>(Items));
				},
				[](SNativeWebUI&, int32) {},
				[](const SNativeWebUI& Widget) { return Widget.GetElementMarkup(TEXT("list")).Contains(TEXT("Item 999<")); }
			},
			{
				TEXT("effects"), TEXT("24 cards with shadows and gradients under a blurred glass panel; a glow moves under the glass every frame"),
				[] {
					FString Body;
					for (int32 Card = 0; Card < 24; ++Card)
					{
						Body += TEXT("<div class=\"card\"/>");
					}
					return MakeDocument(Body + TEXT("<div id=\"mover\" data-style-left=\"x + 'dp'\"/><div id=\"glass\"/>"));
				},
				[](SNativeWebUI& Widget) { SetNumber(Widget, TEXT("x"), 100.0); },
				[](SNativeWebUI& Widget, int32 Frame) { SetNumber(Widget, TEXT("x"), 100.0 + 600.0 * (0.5 + 0.5 * FMath::Sin(Frame * 0.05))); },
				nullptr
			},
		};
		return Scenes;
	}

	double GetMedian(TArray<double> Values)
	{
		Values.Sort();
		return Values.IsEmpty() ? 0.0 : Values[Values.Num() / 2];
	}

	double Get99th(TArray<double> Values)
	{
		Values.Sort();
		return Values.IsEmpty() ? 0.0 : Values[FMath::Clamp(FMath::CeilToInt32(Values.Num() * 0.99) - 1, 0, Values.Num() - 1)];
	}

	FString FormatTime(double Milliseconds)
	{
		return FString::Printf(TEXT("%.3f"), Milliseconds);
	}

	void LogResult(const FNativeWebUIBenchmarkResult& Result)
	{
		UE_LOG(LogNativeWebUI, Display, TEXT("%-10s game %s ms (99%%: %s), update %s, paint %s, render thread %s ms; recorded %d of %d frames; ")
			TEXT("start %.1f ms%s"),
			*Result.Scene, *FormatTime(Result.GameMedian), *FormatTime(Result.Game99th), *FormatTime(Result.UpdateMedian), *FormatTime(Result.PaintMedian),
			*FormatTime(Result.RenderThreadMean), Result.NumRecordings, Result.NumFrames, Result.StartTime,
			Result.bWorks ? TEXT("") : TEXT(" - THE SCENE DID NOT WORK"));
	}

	void RunCommand(const TArray<FString>& Args)
	{
		const FString Scene = Args.IsValidIndex(0) ? Args[0] : TEXT("all");
		const int32 NumFrames = Args.IsValidIndex(1) ? FMath::Max(1, FCString::Atoi(*Args[1])) : 300;
		const TArray<FString> Scenes = Scene == TEXT("all") ? NativeWebUIBenchmark::GetScenes() : TArray<FString>{ Scene };
		UE_LOG(LogNativeWebUI, Display, TEXT("Benchmarking %d scenes for %d frames each. The game stops until it is done."), Scenes.Num(), NumFrames);

		// The first document starts the runtime and loads fonts, which would count towards the first scene's start.
		NativeWebUIBenchmark::Run(TEXT("static"), 1, 1);

		TArray<FNativeWebUIBenchmarkResult> Results;
		for (const FString& Name : Scenes)
		{
			if (const TOptional<FNativeWebUIBenchmarkResult> Result = NativeWebUIBenchmark::Run(Name, NumFrames))
			{
				LogResult(*Result);
				Results.Add(*Result);
			}
			else
			{
				UE_LOG(LogNativeWebUI, Error, TEXT("There is no benchmark scene named '%s'. The scenes are: %s, or all."), *Name,
					*FString::Join(NativeWebUIBenchmark::GetScenes(), TEXT(", ")));
			}
		}
		if (!Results.IsEmpty())
		{
			UE_LOG(LogNativeWebUI, Display, TEXT("Saved the results to %s"), *NativeWebUIBenchmark::Save(Results));
		}
	}

	FAutoConsoleCommand BenchmarkCommand(TEXT("NativeWebUI.Benchmark"),
		TEXT("Measures the plugin's cost in fixed scenes and saves the results to Saved/NativeWebUI/Benchmarks. ")
		TEXT("Arguments: [scene, or all] [frames, 300 by default]. See docs/performance.md."),
		FConsoleCommandWithArgsDelegate::CreateStatic(&RunCommand));
}

TArray<FString> NativeWebUIBenchmark::GetScenes()
{
	TArray<FString> Names;
	for (const FBenchmarkScene& Scene : GetSceneList())
	{
		Names.Add(Scene.Name);
	}
	return Names;
}

TOptional<FNativeWebUIBenchmarkResult> NativeWebUIBenchmark::Run(const FString& SceneName, int32 NumFrames, int32 NumWarmUpFrames, FIntPoint Size)
{
	const FBenchmarkScene* Scene = GetSceneList().FindByPredicate([&](const FBenchmarkScene& Each) { return SceneName == Each.Name; });
	FNativeWebUIRuntime* Runtime = FNativeWebUIRuntime::Get();
	if (!Scene || !Runtime)
	{
		return {};
	}
	FNativeWebUIBenchmarkResult Result;
	Result.Scene = Scene->Name;
	Result.Description = Scene->Description;
	Result.Size = Size;
	Result.NumFrames = NumFrames;

	const FVector2D DrawSize(Size);
	const FGeometry Geometry = FGeometry::MakeRoot(FVector2f(Size), FSlateLayoutTransform());
	FWidgetRenderer WidgetRenderer(false, true);
	TStrongObjectPtr<UTextureRenderTarget2D> Target(FWidgetRenderer::CreateTargetFor(DrawSize, TF_Bilinear, false));
	constexpr float DeltaTime = 1.0f / 60.0f;

	const auto GetStats = [Runtime] { return Runtime->GetRenderer().GetStats(); };
	TArray<double> Game, Update, Paint;
	double RenderThreadSeconds = 0.0;
	const auto DrawFrame = [&](TSharedRef<SNativeWebUI> Widget, TFunctionRef<void()> Change, bool bMeasure)
	{
		const FNativeWebUIRenderStats Before = GetStats();
		const double Start = FPlatformTime::Seconds();
		Change();
		Widget->Tick(Geometry, FPlatformTime::Seconds(), DeltaTime);
		const double UpdateTime = (FPlatformTime::Seconds() - Start) * 1000.0;
		WidgetRenderer.DrawWidget(Target.Get(), Widget, DrawSize, DeltaTime);
		FlushRenderingCommands();
		const FNativeWebUIRenderStats After = GetStats();
		if (bMeasure)
		{
			const double PaintTime = (After.PaintSeconds - Before.PaintSeconds) * 1000.0;
			Update.Add(UpdateTime);
			Paint.Add(PaintTime);
			Game.Add(UpdateTime + PaintTime);
			RenderThreadSeconds += After.RenderThreadSeconds - Before.RenderThreadSeconds;
			Result.NumRecordings += static_cast<int32>(After.NumRecordings - Before.NumRecordings);
		}
		return UpdateTime + (After.PaintSeconds - Before.PaintSeconds) * 1000.0;
	};

	TSharedRef<SNativeWebUI> Widget = SNew(SNativeWebUI);
	{
		const double Start = FPlatformTime::Seconds();
		Scene->SetUp(*Widget);
		Widget->LoadMarkup(Scene->MakeMarkup());
		const double LoadTime = (FPlatformTime::Seconds() - Start) * 1000.0;
		Result.StartTime = LoadTime + DrawFrame(Widget, [] {}, false);
	}
	int32 Frame = 0;
	for (int32 Index = 0; Index < NumWarmUpFrames; ++Index, ++Frame)
	{
		DrawFrame(Widget, [&] { Scene->Change(*Widget, Frame); }, false);
	}
	for (int32 Index = 0; Index < NumFrames; ++Index, ++Frame)
	{
		DrawFrame(Widget, [&] { Scene->Change(*Widget, Frame); }, true);
	}

	if (Scene->Check)
	{
		// A script shows the value in the update after it is set, and layout catches up in the next.
		SetNumber(*Widget, TEXT("v0"), 42.5);
		DrawFrame(Widget, [] {}, false);
		DrawFrame(Widget, [] {}, false);
		Result.bWorks = Scene->Check(*Widget);
	}

	Result.GameMedian = GetMedian(Game);
	Result.Game99th = Get99th(Game);
	Result.UpdateMedian = GetMedian(Update);
	Result.PaintMedian = GetMedian(Paint);
	Result.RenderThreadMean = NumFrames > 0 ? RenderThreadSeconds * 1000.0 / NumFrames : 0.0;
	return Result;
}

FString NativeWebUIBenchmark::Save(TConstArrayView<FNativeWebUIBenchmarkResult> Results)
{
	TSharedRef<FJsonObject> Root = MakeShared<FJsonObject>();
	Root->SetStringField(TEXT("date"), FDateTime::UtcNow().ToIso8601());
	Root->SetStringField(TEXT("engine"), FEngineVersion::Current().ToString());
	Root->SetStringField(TEXT("build"), LexToString(FApp::GetBuildConfiguration()));
	Root->SetBoolField(TEXT("editor"), GIsEditor);
	Root->SetStringField(TEXT("platform"), FPlatformProperties::IniPlatformName());
	Root->SetStringField(TEXT("cpu"), FPlatformMisc::GetCPUBrand().TrimStartAndEnd());
	Root->SetStringField(TEXT("gpu"), FPlatformMisc::GetPrimaryGPUBrand());
	Root->SetStringField(TEXT("rhi"), FApp::GetGraphicsRHI());
	TArray<TSharedPtr<FJsonValue>> Scenes;
	for (const FNativeWebUIBenchmarkResult& Result : Results)
	{
		TSharedRef<FJsonObject> Scene = MakeShared<FJsonObject>();
		Scene->SetStringField(TEXT("scene"), Result.Scene);
		Scene->SetStringField(TEXT("description"), Result.Description);
		Scene->SetNumberField(TEXT("width"), Result.Size.X);
		Scene->SetNumberField(TEXT("height"), Result.Size.Y);
		Scene->SetNumberField(TEXT("frames"), Result.NumFrames);
		Scene->SetNumberField(TEXT("startMs"), Result.StartTime);
		Scene->SetNumberField(TEXT("gameMedianMs"), Result.GameMedian);
		Scene->SetNumberField(TEXT("game99thMs"), Result.Game99th);
		Scene->SetNumberField(TEXT("updateMedianMs"), Result.UpdateMedian);
		Scene->SetNumberField(TEXT("paintMedianMs"), Result.PaintMedian);
		Scene->SetNumberField(TEXT("renderThreadMeanMs"), Result.RenderThreadMean);
		Scene->SetNumberField(TEXT("recordedFrames"), Result.NumRecordings);
		Scene->SetBoolField(TEXT("works"), Result.bWorks);
		Scenes.Add(MakeShared<FJsonValueObject>(Scene));
	}
	Root->SetArrayField(TEXT("scenes"), Scenes);

	FString Json;
	FJsonSerializer::Serialize(Root, TJsonWriterFactory<>::Create(&Json));
	const FString Path = FPaths::ConvertRelativePathToFull(FPaths::ProjectSavedDir() / TEXT("NativeWebUI") / TEXT("Benchmarks")
		/ FString::Printf(TEXT("Benchmark-%s.json"), *FDateTime::Now().ToString(TEXT("%Y%m%d-%H%M%S"))));
	FFileHelper::SaveStringToFile(Json, *Path);
	return Path;
}

#endif
