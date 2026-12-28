// Fragman ve oynanış videosu kaydı. Yalnız geliştirme derlemelerinde vardır; Raft.Tur'un film kipi kullanır.
#include "RaftFilm.h"

#if !UE_BUILD_SHIPPING

#include "AudioDevice.h"
#include "Framework/Application/SlateApplication.h"
#include "HAL/FileManager.h"
#include "HAL/IConsoleManager.h"
#include "ISubmixBufferListener.h"
#include "Misc/App.h"
#include "Misc/CommandLine.h"
#include "Misc/DelayedAutoRegister.h"
#include "Misc/Paths.h"
#include "RHICommandList.h"
#include "RenderingThread.h"
#include "Slate/SlateViewportProvider.h"

namespace
{
	class FFilmSound : public ISubmixBufferListener
	{
	public:
		explicit FFilmSound(const FString& Path) : File(IFileManager::Get().CreateFileWriter(*Path)) {}

		virtual void OnNewSubmixBuffer(const USoundSubmix*, float* AudioData, int32 NumSamples, int32 NumChannels, const int32 SampleRate, double) override
		{
			if (File)
			{
				File->Serialize(AudioData, NumSamples * sizeof(float));
				Samples += NumSamples / NumChannels;
				Rate = SampleRate;
				Channels = NumChannels;
			}
		}
		virtual bool IsRenderingAudio() const override { return true; }

		TUniquePtr<FArchive> File;
		int64 Samples = 0;
		int32 Rate = 0;
		int32 Channels = 0;
	};

	struct FFilm
	{
		void* ReadEnd = nullptr;
		void* WriteEnd = nullptr;
		FProcHandle Encoder;
		FDelegateHandle Hook;
		FAudioDeviceHandle Audio;
		TSharedPtr<FFilmSound, ESPMode::ThreadSafe> Sound;
		TAtomic<int32> Frames = 0;
		FIntPoint Size = FIntPoint(1920, 1080);
		TArray<FColor> Pixels;
	};
	TUniquePtr<FFilm> Film;

	// Çevrimdışı ses her karede, ses aygıtı açılırkenki kare süresi kadar ilerler; motor o süreyi 1/30 başlatır.
	FDelayedAutoRegisterHelper SoundStep(EDelayedRegisterRunPhase::ObjectSystemReady, []
	{
		if (FParse::Param(FCommandLine::Get(), TEXT("DeterministicAudio")))
		{
			FApp::SetDeltaTime(1.0 / 60.0);
		}
	});

	void WriteFrame(SWindow&, ISlateViewportProvider& Provider)
	{
		FRHITexture* Back = Provider.GetBackBufferResource();
		if (!Film || !Back || Back->GetSizeXY() != Film->Size)
		{
			return;
		}
		FRHICommandListImmediate& RHICmdList = FRHICommandListExecutor::GetImmediateCommandList();
		RHICmdList.Transition(FRHITransitionInfo(Back, ERHIAccess::Unknown, ERHIAccess::CopySrc));
		RHICmdList.ReadSurfaceData(Back, FIntRect(FIntPoint::ZeroValue, Film->Size), Film->Pixels, FReadSurfaceDataFlags(RCM_UNorm));
		RHICmdList.Transition(FRHITransitionInfo(Back, ERHIAccess::CopySrc, ERHIAccess::Present));

		const uint8* Data = reinterpret_cast<const uint8*>(Film->Pixels.GetData());
		int32 Left = Film->Pixels.Num() * sizeof(FColor);
		while (Left > 0)
		{
			int32 Written = 0;
			if (!FPlatformProcess::WritePipe(Film->WriteEnd, Data, Left, &Written) || Written <= 0)
			{
				UE_LOG(LogTemp, Error, TEXT("FİLM kare yazılamadı, kodlayıcı kapanmış olabilir"));
				return;
			}
			Data += Written;
			Left -= Written;
		}
		++Film->Frames;
	}
}

void RaftFilm::Start(const UWorld& World, const FString& Folder, const FString& Name)
{
	Stop();
	const FString Path = Folder / Name;
	IFileManager::Get().MakeDirectory(*Folder, true);
	FString Encoder = TEXT("ffmpeg.exe");
	FParse::Value(FCommandLine::Get(), TEXT("FilmEncoder="), Encoder);

	Film = MakeUnique<FFilm>();
	FPlatformProcess::CreatePipe(Film->ReadEnd, Film->WriteEnd, /*bWritePipeLocal=*/true);
	const FString Args = FString::Printf(TEXT("-hide_banner -loglevel error -y -f rawvideo -pixel_format bgra -video_size %dx%d -framerate 60 -i - -an ")
		TEXT("-vf scale=out_color_matrix=bt709:out_range=tv -c:v h264_nvenc -preset p5 -tune hq -rc vbr -cq 15 -b:v 0 -maxrate 90M -bufsize 180M -g 60 -pix_fmt yuv420p ")
		TEXT("-colorspace bt709 -color_primaries bt709 -color_trc bt709 -color_range tv \"%s.mkv\""), Film->Size.X, Film->Size.Y, *Path);
	Film->Encoder = FPlatformProcess::CreateProc(*Encoder, *Args, false, true, true, nullptr, 0, nullptr, nullptr, Film->ReadEnd);
	if (!Film->Encoder.IsValid())
	{
		UE_LOG(LogTemp, Error, TEXT("FİLM kodlayıcı açılamadı: %s"), *Encoder);
	}

	if (IConsoleVariable* Fixed = IConsoleManager::Get().FindConsoleVariable(TEXT("Slate.UseFixedDeltaTime")))
	{
		Fixed->Set(1);
	}
	Film->Audio = World.GetAudioDevice();
	if (Film->Audio.IsValid())
	{
		Film->Sound = MakeShared<FFilmSound, ESPMode::ThreadSafe>(Path + TEXT(".f32"));
		Film->Audio->RegisterSubmixBufferListener(Film->Sound.ToSharedRef(), Film->Audio->GetMainSubmixObject());
	}
	FlushRenderingCommands();
	Film->Hook = FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().AddStatic(&WriteFrame);
	UE_LOG(LogTemp, Display, TEXT("FİLM başladı: %s"), *Path);
}

void RaftFilm::Stop()
{
	if (!Film)
	{
		return;
	}
	FSlateApplication::Get().GetRenderer()->OnBackBufferReadyToPresent().Remove(Film->Hook);
	FlushRenderingCommands();
	if (Film->Sound)
	{
		Film->Audio->UnregisterSubmixBufferListener(Film->Sound.ToSharedRef(), Film->Audio->GetMainSubmixObject());
		FPlatformProcess::Sleep(0.2f);
	}
	FPlatformProcess::ClosePipe(nullptr, Film->WriteEnd);
	FPlatformProcess::WaitForProc(Film->Encoder);
	FPlatformProcess::ClosePipe(Film->ReadEnd, nullptr);
	UE_LOG(LogTemp, Display, TEXT("FİLM bitti: %d kare (%.2f sn), ses %.2f sn, %d Hz, %d kanal"), Film->Frames.Load(), Film->Frames.Load() / 60.0,
		Film->Sound && Film->Sound->Rate ? double(Film->Sound->Samples) / Film->Sound->Rate : 0.0, Film->Sound ? Film->Sound->Rate : 0, Film->Sound ? Film->Sound->Channels : 0);
	Film.Reset();
}

bool RaftFilm::IsOn() { return Film.IsValid(); }
int32 RaftFilm::GetFrame() { return Film ? Film->Frames.Load() : 0; }

#endif
