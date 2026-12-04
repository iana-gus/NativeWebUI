// SPDX-License-Identifier: MIT

#include "NativeWebUIRuntime.h"

#include "HAL/PlatformApplicationMisc.h"
#include "Misc/FileHelper.h"
#include "Misc/PackageName.h"
#include "Misc/Paths.h"
#include "NativeWebUIRenderer.h"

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
			switch (Type)
			{
			case Rml::Log::LT_ALWAYS:
			case Rml::Log::LT_INFO: UE_LOG(LogNativeWebUI, Log, TEXT("%s"), *Text); break;
			case Rml::Log::LT_DEBUG: UE_LOG(LogNativeWebUI, Verbose, TEXT("%s"), *Text); break;
			case Rml::Log::LT_WARNING: UE_LOG(LogNativeWebUI, Warning, TEXT("%s"), *Text); break;
			default: UE_LOG(LogNativeWebUI, Error, TEXT("%s"), *Text); break;
			}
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

		virtual void SetMouseCursor(const Rml::String& Name) override
		{
			if (GRuntime && GRuntime->CursorTarget)
			{
				*GRuntime->CursorTarget = FromRml(Name);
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
			return FFileHelper::LoadFileToArray(File->Data, *FileName) ? reinterpret_cast<Rml::FileHandle>(File.Release()) : 0;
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

	class FDocumentInstancer final : public Rml::ElementInstancerGeneric<Rml::ElementDocument>
	{
		virtual Rml::ElementPtr InstanceElement(Rml::Element* Parent, const Rml::String& Tag, const Rml::XMLAttributes& Attributes) override
		{
			Rml::ElementPtr Document = ElementInstancerGeneric::InstanceElement(Parent, Tag, Attributes);
			Document->SetAttribute("data-model", Rml::String(FNativeWebUIRuntime::DataModelName));
			return Document;
		}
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
	, DocumentInstancer(MakeUnique<FDocumentInstancer>())
{
	Rml::SetSystemInterface(System.Get());
	Rml::SetFileInterface(Files.Get());
	Rml::SetRenderInterface(Renderer.Get());
	verify(Rml::Initialise());
	Rml::Factory::RegisterElementInstancer("body", DocumentInstancer.Get());
}

FNativeWebUIRuntime::~FNativeWebUIRuntime()
{
	Rml::Shutdown();
}

bool FNativeWebUIRuntime::LoadFont(const FString& Path, const FString& Family, bool bBold, bool bItalic)
{
	return Rml::LoadFontFace(ToRml(Path), ToRml(Family), bItalic ? Rml::Style::FontStyle::Italic : Rml::Style::FontStyle::Normal,
		bBold ? Rml::Style::FontWeight::Bold : Rml::Style::FontWeight::Normal);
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
