// Copyright (c) 2026 iana-gus
// SPDX-License-Identifier: MIT

#include "NativeWebUIRuntime.h"

#include "HAL/PlatformApplicationMisc.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "NativeWebUIDocument.h"
#include "NativeWebUIMaterial.h"
#include "NativeWebUIRenderer.h"
#include <lunasvg.h>

DEFINE_LOG_CATEGORY(LogNativeWebUI);

namespace
{
	TUniquePtr<FNativeWebUIRuntime> GRuntime;

	class FSystemInterface final : public Rml::SystemInterface
	{
	public:
		virtual double GetElapsedTime() override { return FPlatformTime::Seconds() - StartTime; }

		virtual bool LogMessage(Rml::Log::Type Type, const Rml::String& Message) override
		{
			const FString Text = FromRml(Message);
			if (FNativeWebUIRuntime::bIsLoadingPreview && Text.StartsWith(TEXT("Syntax error parsing inline property declaration")))
			{
				Type = Rml::Log::LT_DEBUG;
			}
			FNativeWebUIRuntime::Report(Type == Rml::Log::LT_ALWAYS || Type == Rml::Log::LT_INFO ? ELogVerbosity::Log
				: Type == Rml::Log::LT_DEBUG ? ELogVerbosity::Verbose
				: Type == Rml::Log::LT_WARNING ? ELogVerbosity::Warning
				: ELogVerbosity::Error, Text);
			return true;
		}

		virtual void JoinPath(Rml::String& Result, const Rml::String& DocumentPath, const Rml::String& Path) override
		{
			FString Joined = FromRml(Path);
			if (!Joined.StartsWith(TEXT("/")))
			{
				Joined = FPaths::GetPath(FromRml(DocumentPath)) / Joined;
				FPaths::CollapseRelativeDirectories(Joined);
			}
			Result = ToRml(Joined);
		}

		/** Replaces each NSLOCTEXT("Namespace", "Key", "Text") with its text in the current language. */
		virtual int TranslateString(Rml::String& Result, const Rml::String& Source) override
		{
			Result = Source;
			if (Source.find("NSLOCTEXT(") == Rml::String::npos)
			{
				return 0;
			}
			const FString Text = FromRml(Source);
			FString Translated;
			int32 Count = 0;
			for (const TCHAR* Cursor = *Text; *Cursor;)
			{
				FText Value;
				const TCHAR* End = FCString::Strncmp(Cursor, TEXT("NSLOCTEXT("), 10) == 0 ? FTextStringHelper::ReadFromBuffer(Cursor, Value) : nullptr;
				if (End)
				{
					Translated += Value.ToString();
					Cursor = End;
					++Count;
				}
				else
				{
					Translated += *Cursor++;
				}
			}
			Result = ToRml(Translated);
			if (GRuntime && GRuntime->Output)
			{
				GRuntime->Output->bHasTranslations |= Count > 0;
			}
			return Count;
		}

		virtual void SetMouseCursor(const Rml::String& Name) override
		{
			if (GRuntime && GRuntime->Output)
			{
				GRuntime->Output->Cursor = FromRml(Name);
			}
		}

		virtual void ActivateKeyboard(Rml::Vector2f Caret, float LineHeight) override
		{
			if (GRuntime && GRuntime->Output)
			{
				GRuntime->Output->Caret = FBox2f(FVector2f(Caret.x, Caret.y), FVector2f(Caret.x + 1, Caret.y + LineHeight));
			}
		}

		virtual void SetClipboardText(const Rml::String& Text) override { FPlatformApplicationMisc::ClipboardCopy(*FromRml(Text)); }

		virtual void GetClipboardText(Rml::String& Text) override
		{
			FString Clipboard;
			FPlatformApplicationMisc::ClipboardPaste(Clipboard);
			Text = ToRml(Clipboard);
		}

	private:
		const double StartTime = FPlatformTime::Seconds();
	};

	/** True if a style sheet holds nothing but white space, comments and a UTF-8 byte order mark. */
	bool IsBlankStyleSheet(const TArray<uint8>& Data)
	{
		int32 Index = Data.Num() >= 3 && Data[0] == 0xEF && Data[1] == 0xBB && Data[2] == 0xBF ? 3 : 0;
		while (Index < Data.Num())
		{
			const uint8 Byte = Data[Index];
			if (Byte == ' ' || Byte == '\t' || Byte == '\r' || Byte == '\n' || Byte == '\f')
			{
				++Index;
			}
			else if (Byte == '/' && Index + 1 < Data.Num() && Data[Index + 1] == '*')
			{
				// As in RmlUi, a comment that is not closed lasts to the end.
				Index += 2;
				while (Index < Data.Num() && !(Data[Index] == '*' && Index + 1 < Data.Num() && Data[Index + 1] == '/'))
				{
					++Index;
				}
				Index += 2;
			}
			else
			{
				return false;
			}
		}
		return true;
	}

	/** Reads through Unreal's file system, so files inside .pak and IoStore containers work in packaged games. */
	class FFileInterface final : public Rml::FileInterface
	{
		struct FOpenFile
		{
			TArray<uint8> Data;
			int64 Offset = 0;
		};

	public:
		virtual Rml::FileHandle Open(const Rml::String& Path) override
		{
			TUniquePtr<FOpenFile> File = MakeUnique<FOpenFile>();
			const FString FileName = FNativeWebUIRuntime::ResolvePath(FromRml(Path));
			if (!FFileHelper::LoadFileToArray(File->Data, *FileName))
			{
				return 0;
			}
			// RmlUi takes a style sheet without rules for one that failed to load, and logs an error for each document that links it.
			// An empty rule without a selector makes it an empty sheet, which loads.
			const FString Extension = FPaths::GetExtension(FileName);
			if ((Extension == TEXT("rcss") || Extension == TEXT("css")) && IsBlankStyleSheet(File->Data))
			{
				File->Data = { '{', '}' };
			}
			return reinterpret_cast<Rml::FileHandle>(File.Release());
		}

		virtual void Close(Rml::FileHandle Handle) override { delete reinterpret_cast<FOpenFile*>(Handle); }

		virtual size_t Read(void* Buffer, size_t Size, Rml::FileHandle Handle) override
		{
			FOpenFile& File = *reinterpret_cast<FOpenFile*>(Handle);
			const int64 Count = FMath::Min<int64>(Size, File.Data.Num() - File.Offset);
			FMemory::Memcpy(Buffer, File.Data.GetData() + File.Offset, Count);
			File.Offset += Count;
			return Count;
		}

		virtual bool Seek(Rml::FileHandle Handle, long Offset, int Origin) override
		{
			FOpenFile& File = *reinterpret_cast<FOpenFile*>(Handle);
			const int64 Base = Origin == SEEK_SET ? 0 : Origin == SEEK_CUR ? File.Offset : File.Data.Num();
			const int64 Target = Base + Offset;
			if (Target < 0 || Target > File.Data.Num())
			{
				return false;
			}
			File.Offset = Target;
			return true;
		}

		virtual size_t Tell(Rml::FileHandle Handle) override { return reinterpret_cast<FOpenFile*>(Handle)->Offset; }
	};
}

FNativeWebUIRuntime* FNativeWebUIRuntime::Get()
{
	check(IsInGameThread());
	if (!GRuntime && !IsEngineExitRequested())
	{
		GRuntime.Reset(new FNativeWebUIRuntime());
		for (const TCHAR* Family : { TEXT("Roboto"), TEXT("sans-serif") })
		{
			GRuntime->LoadFont(TEXT("/Engine/Slate/Fonts/Roboto-Regular.ttf"), Family, false, false);
			GRuntime->LoadFont(TEXT("/Engine/Slate/Fonts/Roboto-Bold.ttf"), Family, true, false);
			GRuntime->LoadFont(TEXT("/Engine/Slate/Fonts/Roboto-Italic.ttf"), Family, false, true);
			GRuntime->LoadFont(TEXT("/Engine/Slate/Fonts/Roboto-BoldItalic.ttf"), Family, true, true);
		}
		// Text in SVG images uses Roboto whatever font it names, since LunaSVG cannot use the operating system's fonts or
		// RmlUi's. LunaSVG keeps the fonts until the program ends.
		static TArray<TArray<uint8>> SvgFonts;
		if (SvgFonts.IsEmpty())
		{
			for (const auto& [Name, bBold, bItalic] : { MakeTuple(TEXT("Regular"), false, false), MakeTuple(TEXT("Bold"), true, false),
				MakeTuple(TEXT("Italic"), false, true), MakeTuple(TEXT("BoldItalic"), true, true) })
			{
				TArray<uint8>& Data = SvgFonts.AddDefaulted_GetRef();
				if (FFileHelper::LoadFileToArray(Data, *ResolvePath(FString::Printf(TEXT("/Engine/Slate/Fonts/Roboto-%s.ttf"), Name))))
				{
					// An empty family makes it the font for every family.
					lunasvg_add_font_face_from_data("", bBold, bItalic, Data.GetData(), Data.Num(), nullptr, nullptr);
				}
			}
		}
		// Used for characters that a document's own font lacks: Chinese, Japanese, Korean and Thai.
		for (const TCHAR* Family : { TEXT("DroidSansFallback"), TEXT("NotoSansThai-Regular") })
		{
			GRuntime->LoadFont(FString::Printf(TEXT("/Engine/Slate/Fonts/%s.ttf"), Family), Family, false, false, true);
		}
	}
	return GRuntime.Get();
}

bool FNativeWebUIRuntime::IsRunning()
{
	return GRuntime.IsValid();
}

void FNativeWebUIRuntime::Shutdown()
{
	GRuntime.Reset();
}

FNativeWebUIRuntime::FNativeWebUIRuntime()
	: System(MakeUnique<FSystemInterface>())
	, Files(MakeUnique<FFileInterface>())
	, Renderer(MakeUnique<FNativeWebUIRenderer>())
	, DocumentInstancer(MakeUnique<Rml::ElementInstancerGeneric<FNativeWebUIDocument>>())
{
	Rml::SetSystemInterface(System.Get());
	Rml::SetFileInterface(Files.Get());
	Rml::SetRenderInterface(Renderer.Get());
	verify(Rml::Initialise());
	// As RmlUi's nav-left and nav-right, it belongs to the element that the selection reaches and is not inherited.
	NavAdjustProperty = Rml::StyleSheetSpecification::RegisterProperty("nav-adjust", "none", false)
		.AddParser("keyword", "none, horizontal")
		.GetId();
	Rml::Factory::RegisterElementInstancer("body", DocumentInstancer.Get());
	Materials = MakeUnique<FNativeWebUIMaterials>(*Renderer);
}

FNativeWebUIRuntime::~FNativeWebUIRuntime()
{
#if WITH_NATIVEWEBUI_INSPECTOR
	FNativeWebUIInspector::OnRuntimeShutdown();
#endif
	Rml::Shutdown();
}

void FNativeWebUIRuntime::Report(ELogVerbosity::Type Verbosity, const FString& Text)
{
	switch (Verbosity)
	{
	case ELogVerbosity::Fatal:
	case ELogVerbosity::Error: UE_LOG(LogNativeWebUI, Error, TEXT("%s"), *Text); break;
	case ELogVerbosity::Warning: UE_LOG(LogNativeWebUI, Warning, TEXT("%s"), *Text); break;
	case ELogVerbosity::Verbose:
	case ELogVerbosity::VeryVerbose: UE_LOG(LogNativeWebUI, Verbose, TEXT("%s"), *Text); break;
	default: UE_LOG(LogNativeWebUI, Log, TEXT("%s"), *Text); break;
	}
#if WITH_NATIVEWEBUI_INSPECTOR
	if (GRuntime && GRuntime->Output)
	{
		GRuntime->Output->Log.Add(Verbosity, Text);
	}
#endif
}

bool FNativeWebUIRuntime::LoadFont(const FString& Path, const FString& Family, bool bBold, bool bItalic, bool bIsFallback)
{
	return Rml::LoadFontFace(ToRml(Path), ToRml(Family), bItalic ? Rml::Style::FontStyle::Italic : Rml::Style::FontStyle::Normal,
		bBold ? Rml::Style::FontWeight::Bold : Rml::Style::FontWeight::Normal, bIsFallback);
}

FString FNativeWebUIRuntime::ResolvePath(const FString& Path)
{
	FString FileName;
	if (Path.StartsWith(TEXT("/")) && FPackageName::TryConvertLongPackageNameToFilename(Path, FileName))
	{
		return FileName;
	}
	return FPaths::ProjectContentDir() / Path;
}
