/**
 * @file FGameApplication.cpp
 * @brief 내보낸 프로젝트의 시작 장면을 에디터 없이 실행하는 게임 애플리케이션입니다.
 * @ingroup Game
 */

#include "FGameApplication.h"
#include "Core/Literals/UnitLiterals.h"
#include "GameReflection.h"
#include "PhysicsRuntimeReflection.h"
#include "Core/Base/ErrorHandler.h"
#include "Core/FilePath.h"
#include "Core/Log/Log.h"
#include "Core/Stats.h"
#include "Engine/APlayerController.h"
#include "Engine/FWorldContext.h"
#include "Engine/UGameInstance.h"
#include "Engine/SceneSerializer.h"
#include "Engine/UWorld.h"
#include "Engine/WorldPartition/FCellSerializer.h"

#include <algorithm>

using namespace Core::Literals;

namespace Game {

    DEFINE_LOG_CATEGORY_STATIC(LogGame, Log, All);

    /**
     * @brief Game 모듈의 리플렉션 타입을 등록합니다.
     */
    Game::FGameApplication::FGameApplication() {
        PhysicsRuntime::ReflectionModules::RegisterPhysicsRuntimeTypes();
        Game::ReflectionModules::RegisterGameTypes();
    }

    /**
     * @brief 메시지 처리기, 뷰포트, 엔진, 렌더러와 창을 정리합니다.
     */
    Game::FGameApplication::~FGameApplication() {
        Shutdown();
    }

    /**
     * @brief 프로젝트를 초기화하고 창이 닫히거나 월드가 정지할 때까지 프레임 루프를 실행합니다.
     */
    int Game::FGameApplication::Run(const std::filesystem::path& ProjectFile) {
        Core::FString Error{};

        MACAW_LOG(LogGame, Log, "Opening game project '{}'.", Core::FilePath::ToGenericUtf8(ProjectFile));

        if (!Initialize(ProjectFile, Error)) {
            MACAW_LOG(LogGame, Error, "Cannot initialize game project '{}'. {}", Core::FilePath::ToGenericUtf8(ProjectFile), Error);

            return ReportFailure(Error);
        }

        mTimer.Tick();

        while (mPlatform.PumpMessages()) {
            if (mPlatform.IsMinimized()) {
                mPlatform.ReleaseMouseCapture();
                mPlatform.GetInput().SetGameInputEnabled(false);
                mTimer.Tick();
                MsgWaitForMultipleObjects(0, nullptr, false, 16, QS_ALLINPUT);

                continue;
            }

            const Core::FScopedStatFrame StatFrame{};
            const Core::FTime DeltaTime{mTimer.Tick()};

            mRenderer.BeginFrame(mPlatform.GetWidth(), mPlatform.GetHeight());

            if (!mViewport->Resize(mPlatform.GetWidth(), mPlatform.GetHeight())) {
                return ReportFailure("Cannot resize the game viewport");
            }

            mPlatform.GetInput().SetGameInputEnabled(true);

			Engine::UWorld* InputWorld{mEngine.GetWorld()};

            // 인게임은 커서를 숨기고 창 안에 가둬 상대 입력으로 시점을 돌리고(화면 끝에서 멈추지 않음),
            // UI 화면(커서 표시 또는 UI 입력 모드)에서는 커서를 그대로 보여 마우스로 클릭하게 한다
            {
                const Engine::APlayerController* Controller{InputWorld != nullptr ? InputWorld->GetFirstPlayerController() : nullptr};

                if (Controller == nullptr) {
                    mPlatform.ReleaseMouseCapture();
                } else {
                    const bool ShowCursor{Controller->ShouldShowMouseCursor() || Controller->GetInputMode() != Engine::EPlayerInputMode::GameOnly};
                    const RECT Bounds{0, 0, static_cast<LONG>(mPlatform.GetWidth()), static_cast<LONG>(mPlatform.GetHeight())};

                    mPlatform.CaptureMouse(Bounds, ShowCursor);
                }
            }

            // 일시정지 중에도 입력을 넘겨 일시정지 메뉴 등이 받을 수 있게 한다
            if (InputWorld != nullptr && (InputWorld->GetPlayState() == Engine::EWorldPlayState::Playing || InputWorld->GetPlayState() == Engine::EWorldPlayState::Paused)) {
                mGameClient.ProcessInput(mPlatform.GetInput(), DeltaTime.GetBase());
            }

            mEngine.Tick(DeltaTime, false);

            Engine::FWorldHandle Replacement{};
            Core::FString TransitionError{};
            const bool SceneChanged{mEngine.ProcessSceneTransition(mEngine.GetWorldHandle(), Replacement, TransitionError)};

            if (SceneChanged && !mGameClient.SetWorld(Replacement)) {
                return ReportFailure("Cannot connect the new game scene");
            }

            if (!TransitionError.empty()) {
                if (SceneChanged && mEngine.GetWorld() == nullptr) {
                    return ReportFailure(TransitionError);
                }

                Core::ErrorHandler::Report("Scene transition", TransitionError, Core::ErrorHandler::EErrorLevel::Warning);
            }

			const Engine::FWorldContext* ActiveContext{mEngine.GetWorldContext(mEngine.GetWorldHandle())};
			const bool LoadingScene{ActiveContext != nullptr && ActiveContext->IsLoadingScene()};
            Engine::UWorld* World{ActiveContext != nullptr ? ActiveContext->GetWorld() : nullptr};

			// 게임 코드가 종료를 요청하면 루프를 빠져나가 정상 종료 절차를 밟음
			if (const Engine::UGameInstance* GameInstance{ActiveContext != nullptr ? ActiveContext->GetGameInstance() : nullptr}; GameInstance != nullptr && GameInstance->IsQuitRequested()) {
				break;
			}

			// 비동기 로딩 중에는 월드가 비어 있어도 로딩 UI 출력을 계속 진행
			if (!LoadingScene) {
				if (World == nullptr || World->GetActiveCamera() == nullptr) {
					return ReportFailure("The game world has no active camera");
				}

				if (World->GetPlayState() == Engine::EWorldPlayState::Stopped) {
					break;
				}
			}

            mEngine.SynchronizeWorld();
            mViewport->Draw();

            if (!mRenderer.CopyToBackBuffer(mViewport->GetRenderTarget())) {
                return ReportFailure("Cannot display the game viewport");
            }

            mRenderer.Present();
        }

        Shutdown();

        return 0;
    }

    /**
     * @brief 프로젝트를 열고 창, 렌더러, 엔진을 초기화한 뒤 시작 장면으로 게임 월드를 시작합니다.
     */
    bool Game::FGameApplication::Initialize(const std::filesystem::path& ProjectFile, Core::FString& Error) {
        if (!mProject.Open(ProjectFile, Error)) {
            return false;
        }

        const std::wstring Title{Core::FilePath::FromUtf8(mProject.GetName()).wstring()};

        if (!mPlatform.Create(Title.c_str(), 1280, 720)) {
            Error = "Cannot create the game window";

            return false;
        }

        mRenderer.SetProjectPaths(*mProject.GetAssets(), mProject.GetRootPath() / "Saved/ShaderCache", mProject.UsesForwardShading());
        mEngine.SetProject(&mProject);

        if (!mRenderer.Initialize(mPlatform.GetWindowHandle(), mPlatform.GetWidth(), mPlatform.GetHeight()) || !mEngine.Initialize(&mRenderer)) {
            Error = "Cannot initialize the game renderer or engine";

            return false;
        }

        // 에디터 Play 창처럼 VSync 없이 그린다. VSync를 켜면 프레임이 주사율 간격을 조금만 넘겨도 다음 주사까지 기다려 크게 떨어진다
        // 창 모드에서만 적용되며, 장치가 화면 찢김을 지원하지 않으면 VSync가 그대로 켜져 있다
        mRenderer.SetAllowTearing(true);

        const Core::FString& Startup{mProject.GetStartupScene()};

        MACAW_LOG(LogGame, Log, "Loading game startup scene '{}'.", Startup);

        const std::filesystem::path ScenePath{mProject.GetAssets()->ResolvePath(Core::FilePath::FromUtf8(Startup), Error)};
        std::unique_ptr<Engine::FWorldContext> Context{};

		if (!ScenePath.empty()) {
			bool HandledPartition{};

			if (!Engine::FCellSerializer::TryLoadPartitionedScene(ScenePath, mProject.GetAssets(), Engine::EWorldType::Game, false, Context, HandledPartition, Error)) {
				if (!HandledPartition) {
					Context = Engine::FSceneSerializer::Load(ScenePath, Error, mProject.GetAssets(), Engine::EWorldType::Game);
				}
			}
		}

        if (Context == nullptr) {
            return false;
        }

        if (Context->GetWorld()->GetActiveCamera() == nullptr) {
            Error = "The startup scene requires an active world camera. Set one in the editor and save the scene.";

            return false;
        }


        if (!mEngine.ReplaceWorld(std::move(Context)) || !mGameClient.SetWorld(mEngine.GetWorldHandle()) || !mEngine.GetWorld()->BeginPlay()) {
            Error = "Cannot start the game world";

            return false;
        }

		if (Engine::FWorldContext* ActiveContext{mEngine.GetWorldContext(mEngine.GetWorldHandle())}) {
			ActiveContext->GetTransitionState().mCurrentScenePath = Startup;
		}

        mViewport = std::make_unique<Engine::FSceneViewport>(&mRenderer, &mGameClient);

        MACAW_LOG(LogGame, Log, "Game world started from '{}'.", Startup);

        return true;
    }

    /**
     * @brief 오류를 기록하고 오류 대화상자를 표시합니다.
     */
    int Game::FGameApplication::ReportFailure(const Core::FString& Error) const {
        Core::ErrorHandler::Report("Game", Error, Core::ErrorHandler::EErrorLevel::Error);

        MessageBoxW(mPlatform.GetWindowHandle(), Core::FilePath::FromUtf8(Error).c_str(), L"Cannot Run Game", MB_OK | MB_ICONERROR);

        return 1;
    }

    /**
     * @brief 메시지 처리기, 뷰포트, 엔진, 렌더러와 창을 역순으로 정리합니다.
     */
    void Game::FGameApplication::Shutdown() {
        mPlatform.GetInput().SetGameInputEnabled(false);
        mViewport.reset();
        mGameClient.SetWorld({});
        mEngine.Shutdown();
        mEngine.SetProject(nullptr);
        mRenderer.Shutdown();
        mPlatform.Shutdown();
    }

}
