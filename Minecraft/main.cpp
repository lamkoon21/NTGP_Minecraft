#define  _CRT_SECURE_NO_WARNINGS


#include "header/network/net_client.h"
#include "header/texture/texture.h"
#include "header/character/character.h"
#include "header/renderer/renderer.h"
#include "header/world/world.h"
#include "header/title/title.h"
#include "header/multi/multi.h"
#include "header/pause/pause.h"
#include "header/ui/ui.h"
#include <random>
#include <chrono>
#include <filesystem>
#include <vector>
#include <iostream>

std::random_device rd;
std::mt19937 gen(rd());
std::uniform_int_distribution<int> dis(0, 1000);

//서버로부터 받은 월드 시드
int pendingServerSeed = 0;
static bool pendingHasSavedPos = false;
static glm::vec3 pendingSavedPos(0.0f);
constexpr unsigned int multiTimerInterval = 50;
static bool multiTimerActive = false;
static bool multiplayerPlaying = false;
static bool wasPlaying = false;
static HWND gameWindow = NULL;

// 게임 창이 현재 활성 상태이고 최소화되지 않았는지 확인
static bool IsGameWindowFocused()
{
	return gameWindow != NULL &&
		GetForegroundWindow() == gameWindow &&
		!IsIconic(gameWindow);
}

// 마지막 이동 상태 확인 이후 실행한 고정 갱신 횟수
static int moveSendStep = 0;


int screenWidth = 1280;
int screenHeight = 720;

class Light
{
public:
	glm::vec3 pos = glm::vec3(0.0f, 10.0f, 0.0f);
	glm::vec3 colors[4] = {
		{1.0f, 1.0f, 1.0f},
		{1.0f, 0.3f, 0.3f},
		{0.3f, 1.0f, 0.3f},
		{0.3f, 0.3f, 1.0f}
	};
	float r = 7.0f;
	float deg = 0.0f;

	void setPos()
	{
		pos.x = r * glm::sin(glm::radians(deg));
		pos.z = r * glm::cos(glm::radians(deg));
	}
};


void InitBuffer();

int nowX = screenWidth / 2;
int nowY = screenHeight / 2;
static int ignoreMouseSteps = 0;

// UI 글자가 정수 픽셀 배율(240p 기준)로 표시되는 중앙 16:9 뷰포트 계산
static bool GetUiViewport(int width, int height, int& vx, int& vy, int& vw, int& vh)
{
	if (width <= 0 || height <= 0)
		return false;

	const int scaleX = (width * 3) / 1280;
	const int scaleY = height / 240;
	const int scale = (scaleX < scaleY) ? scaleX : scaleY;

	if (scale >= 1)
	{
		vw = (1280 * scale + 1) / 3;
		vh = 240 * scale;
	}
	else if (width * 9 > height * 16)
	{
		vh = height;
		vw = (height * 16) / 9;
	}
	else
	{
		vw = width;
		vh = (width * 9) / 16;
	}

	if (vw <= 0 || vh <= 0)
		return false;

	vx = (width - vw) / 2;
	vy = (height - vh) / 2;
	return true;
}

// 16:9 비율을 유지하며 창 전체를 채우는 배경 뷰포트 설정
static void SetCoverViewport(int width, int height)
{
	int bx = 0, by = 0, bw = width, bh = height;
	if (width * 9 > height * 16)
	{
		bh = (width * 9 + 15) / 16;
		by = (height - bh) / 2;
	}
	else
	{
		bw = (height * 16 + 8) / 9;
		bx = (width - bw) / 2;
	}
	glViewport(bx, by, bw, bh);
}

// 창 좌표를 중앙 16:9 UI 뷰포트 기준 NDC 좌표로 변환
static bool ScreenToUiNdc(int x, int y, float& outX, float& outY)
{
	int vx, vy, vw, vh;
	if (!GetUiViewport(screenWidth, screenHeight, vx, vy, vw, vh))
		return false;

	outX = 2.0f * (static_cast<float>(x - vx) / static_cast<float>(vw)) - 1.0f;
	outY = 2.0f * (static_cast<float>(screenHeight - y - vy) / static_cast<float>(vh)) - 1.0f;
	return true;
}

Light light;
UI gui;
bool left_button = false, right_button = false;

void Display();
void Reshape(int w, int h);
void Keyboard(unsigned char key, int x, int y);
void IdleFunction();
void MultiplayerTimer(int);
void SpecialKeyboard(int key, int x, int y);
void Motion(int x, int y);
void PassiveMotion(int x, int y);
void Mouse(int button, int state, int x, int y);
void MouseWheel(int button, int dir, int x, int y);

void CreateWorld(int seed, World*& targetWorld, Character*& targetPlayer,
	bool hasSavedPos = false, glm::vec3 savedPos = glm::vec3(0.0f));

Character* player = nullptr;
Renderer renderer;
GLuint VBO;
World* world = nullptr;
static World* singleWorld = nullptr;
static Character* singlePlayer = nullptr;
static World* multiWorld = nullptr;
static Character* multiPlayer = nullptr;

// 활성 월드와 플레이어 및 렌더러 참조 갱신
static void SetActiveWorld(World* targetWorld, Character* targetPlayer)
{
	world = targetWorld;
	player = targetPlayer;
	renderer.camera = (player != nullptr) ? &player->camera : nullptr;
	renderer.player = player;
}

// 멀티플레이 전용 플레이어와 월드 해제
static void DestroyMultiWorld()
{
	if (world == multiWorld || player == multiPlayer)
		SetActiveWorld(nullptr, nullptr);

	delete multiPlayer;
	multiPlayer = nullptr;
	delete multiWorld;
	multiWorld = nullptr;
}

// 싱글플레이 월드 최초 생성 또는 기존 월드 복귀
static void EnterSingleplayer()
{
	if (singleWorld == nullptr || singlePlayer == nullptr)
		CreateWorld(dis(gen), singleWorld, singlePlayer);
	else
		SetActiveWorld(singleWorld, singlePlayer);

	left_button = false;
	right_button = false;
	player->ClearInput();
	renderer.SetupGL();
	glutSetCursor(GLUT_CURSOR_NONE);
}
//------------------------------------
Title title;
Pause pause;
Multi multi;

// 일시정지 메뉴 진입 시 입력 초기화와 커서 표시
static void OpenPauseMenu()
{
	pause.go_to_pause = true;
	pause.escape = true;
	pause.select_pause_menu = 0;
	left_button = false;
	right_button = false;
	if (player != nullptr)
		player->ClearInput();
	glutSetCursor(GLUT_CURSOR_LEFT_ARROW);
}

void UpdateMenu()
{
	// 타이틀 -> 멀티 화면
	if (title.go_to_multi)
	{
		title.go_to_multi = false;
		title.game_start = false;
		title.select_menu = 0;

		multi.Open("");
		if (!multiTimerActive)
		{
			multiTimerActive = true;
			glutTimerFunc(multiTimerInterval, MultiplayerTimer, 0);
		}
	}

	// 접속 또는 로딩 중 취소 요청 시 연결 종료 요청 후 오류 화면 전환
	else if (multi.request_cancel)
	{
		RequestDisconnect();

		const bool duringLoading = multi.is_loading;
		multi.OpenError("Canceled", duringLoading);
	}

	// 멀티 화면 또는 일시정지 -> 타이틀
	else if (multi.go_to_title || pause.go_to_title)
	{
		RequestDisconnect();
		DestroyMultiWorld();

		title.go_to_multi = false;
		title.game_start = false;
		title.select_menu = 0;

		wasPlaying = false;
		multiplayerPlaying = false;
		multi.is_open = false;
		multi.is_loading = false;
		multi.is_error = false;
		multi.is_connection_lost = false;
		multi.go_to_title = false;
		multi.request_connect = false;
		multi.request_cancel = false;
		multi.select_menu = 0;

		pause.go_to_title = false;
		pause.go_to_pause = false;
		pause.escape = false;
		pause.select_pause_menu = 0;

		glDisable(GL_DEPTH_TEST);
		glDisable(GL_CULL_FACE);
		glutSetCursor(GLUT_CURSOR_LEFT_ARROW);
	}

	glutIdleFunc(title.game_start ? IdleFunction : NULL);
}


static bool SetResourceDirectory()
{
    std::vector<wchar_t> path(32768);
    const DWORD length = GetModuleFileNameW(nullptr, path.data(), static_cast<DWORD>(path.size()));
    if (length == 0 || length >= path.size()) {
        std::cerr << "Cannot locate the executable directory.\n";
        return false;
    }
    const auto directory = std::filesystem::path(path.data()).parent_path();
    std::error_code error;
    std::filesystem::current_path(directory, error);
    if (error) {
        std::cerr << "Cannot select the resource directory: " << error.message() << '\n';
        return false;
    }
    if (!std::filesystem::is_directory("resource", error) ||
        !std::filesystem::is_directory("shader", error)) {
        std::cerr << "Keep the resource and shader folders beside MineCraft.exe.\n";
        return false;
    }
    return true;
}

int main(int argc, char** argv)
{
    if (!SetResourceDirectory()) return EXIT_FAILURE;
	glutInit(&argc, argv);
	glutInitDisplayMode(GLUT_DOUBLE | GLUT_RGBA | GLUT_DEPTH);
	glutInitWindowSize(screenWidth, screenHeight);
	glutInitWindowPosition(300, 150);

	glutCreateWindow("Minecraft alpha 0.0.0");
	gameWindow = GetActiveWindow();
	glewExperimental = GL_TRUE;
	if (glewInit() != GLEW_OK) {
		std::cerr << "Unable to initialize GLEW ... exiting" << std::endl;
		exit(EXIT_FAILURE);
	}
	else {
		std::cout << "GLEW OK\n";
	}

	glutDisplayFunc(Display);
	glutReshapeFunc(Reshape);
	glutKeyboardFunc(Keyboard);
	glutSpecialFunc(SpecialKeyboard);
	glutMotionFunc(Motion);
	glutPassiveMotionFunc(PassiveMotion);
	glutMouseFunc(Mouse);
	glutMouseWheelFunc(MouseWheel);

	EnterTexture();
	title.EnterTexture_title();
	pause.EnterTexture_pause();
	multi.EnterTexture_multi();

	InitBuffer();

	glutSetOption(GLUT_ACTION_ON_WINDOW_CLOSE, GLUT_ACTION_CONTINUE_EXECUTION);
	glutMainLoop();

	// 창 종료 시 진행 중인 네트워크 연결 종료 요청 후 최대 1초 동안 정리 대기
	RequestDisconnect();
	const ULONGLONG disconnectDeadline = GetTickCount64() + 1000;
	while (!FinishDisconnect() && GetTickCount64() < disconnectDeadline)
		Sleep(10);

	return 0;
}

void CreateWorld(int seed, World*& targetWorld, Character*& targetPlayer, bool hasSavedPos, glm::vec3 savedPos)
{
	if (world == targetWorld || player == targetPlayer)
		SetActiveWorld(nullptr, nullptr);

	if (targetPlayer != nullptr)
	{
		delete targetPlayer;
		targetPlayer = nullptr;
	}

	if (targetWorld != nullptr)
	{
		delete targetWorld;
		targetWorld = nullptr;
	}

	targetWorld = new World(seed);
	targetWorld->GenerateWorld();
	targetWorld->Init();

	const bool useSavedPos = hasSavedPos &&
		std::isfinite(savedPos.x) && std::isfinite(savedPos.y) && std::isfinite(savedPos.z);
	targetPlayer = useSavedPos ? new Character(targetWorld, savedPos) : new Character(targetWorld);
	targetPlayer->Init();

	targetWorld->SetPlayerPos(targetPlayer->camera.Position);
	if (useSavedPos)
		targetWorld->Update();

	SetActiveWorld(targetWorld, targetPlayer);
}

// 접속 실패 결과를 오류 화면 표시 문구로 변환
static const char* JoinErrorReason(const JoinResult& result)
{
	if (result.rejectReason == JOIN_REJECT_FULL)
		return "Server is full";
	if (result.rejectReason == JOIN_REJECT_VERSION)
		return "Version mismatch";

	const std::string error = result.errorMessage != nullptr ? result.errorMessage : "";
	if (error == "Connection timed out" || error == "Join response timed out")
		return "No response";
	if (error == "Connection cancelled")
		return "Canceled";
	if (error == "Connection interrupted" || error == "Server connection closed during join")
		return "Disconnected";
	return "Connection failed";
}

void StartMultiplayer()
{
	enum class StartState
	{
		Idle,
		Connecting,
		PreparingWorld,
		Loading
	};
	static StartState state = StartState::Idle;

	if (!multi.is_open)
		return;

	switch (state)
	{
	case StartState::Idle:
		if (!multi.request_connect)
			return;

		if (BeginConnect(multi.ip.c_str()))
		{
			state = StartState::Connecting;
			multi.Open("Connecting...");
		}
		else
			multi.OpenError("Connection failed", false);
		glutPostRedisplay();
		return;

	case StartState::Connecting:
	{
		if (multi.message != "Connecting...")
		{
			state = StartState::Idle;
			return;
		}
		JoinResult result;
		if (!TakeJoinResult(result))
			return;

		state = StartState::Idle;
		if (!result.success)
		{
			const char* reason = JoinErrorReason(result);
			multi.OpenError(reason, std::string(reason) == "Disconnected");
			glutPostRedisplay();
			return;
		}

		// 서버 시드와 초기 패킷 개수 저장 후 로딩 화면 표시
		pendingServerSeed = result.seed;
		pendingHasSavedPos = result.hasSavedPos;
		pendingSavedPos = glm::vec3(result.savedX, result.savedY, result.savedZ);
		multi.message.clear();
		multi.is_loading = true;
		multi.initial_packet_count = result.initialPacketCount;
		multi.applied_packet_count = 0;
		multi.OpenLoading(result.initialPacketCount);
		state = StartState::PreparingWorld;
		glutPostRedisplay();
		return;
	}

	case StartState::PreparingWorld:
		if (!multi.is_loading)
		{
			state = StartState::Idle;
			return;
		}
		if (!ProcessPackets(nullptr))
		{
			state = StartState::Idle;
			RequestDisconnect();
			multi.OpenError("Disconnected", true);
			glutPostRedisplay();
			return;
		}
		CreateWorld(pendingServerSeed, multiWorld, multiPlayer, pendingHasSavedPos, pendingSavedPos);
		state = StartState::Loading;
		return;

	case StartState::Loading:
		if (!multi.is_loading)
		{
			state = StartState::Idle;
			return;
		}
		if (!ProcessPackets(multiWorld))
		{
			state = StartState::Idle;
			RequestDisconnect();

			DestroyMultiWorld();
			multi.OpenError("Disconnected", true);

			glutPostRedisplay();
			return;
		}

		if (multi.applied_packet_count != InitialPacketsApplied())
		{
			multi.applied_packet_count = InitialPacketsApplied();
			glutPostRedisplay();
		}
		if (multi.applied_packet_count < multi.initial_packet_count)
			return;

		std::cout << "\rLoading... 100%   " << std::endl;

		// 초기 블록 변경 반영 후 최초 입장 스폰 높이 재조정
		if (!pendingHasSavedPos && multiWorld != nullptr && multiPlayer != nullptr)
		{
			multiPlayer->SetPosition(multiWorld->GetStartPos());
			multiWorld->SetPlayerPos(multiPlayer->camera.Position);
		}

		state = StartState::Idle;
		multi.is_loading = false;
		multi.is_open = false;
		title.game_start = true;
		wasPlaying = false;
		left_button = false;
		right_button = false;
		renderer.SetupGL();
		glutSetCursor(GLUT_CURSOR_NONE);
		glutIdleFunc(IdleFunction);
		glutPostRedisplay();
		return;
	}
}

void MultiplayerTimer(int)
{
	static int lastFrame = -1;

	// 이전 연결 정리 완료 전까지 재접속 요청 보류
	if (!FinishDisconnect()) {
		glutTimerFunc(multiTimerInterval, MultiplayerTimer, 0);
		return;
	}

	if (multi.is_open)
	{
		StartMultiplayer();
		multiplayerPlaying = title.game_start;
	}

	// 멀티 화면 애니메이션
	if (multi.is_open)
	{
		int frame = multi.AnimationFrame();
		if (frame != lastFrame)
			glutPostRedisplay();
		lastFrame = frame;
	}

	if (multi.is_open || multiplayerPlaying)
		glutTimerFunc(multiTimerInterval, MultiplayerTimer, 0);
	else
	{
		multiTimerActive = false;
		lastFrame = -1;
	}
}

void InitBuffer()
{
	// createworld 에서 진행 -> 기존 사항 비활성화
	/*
		player->Init();
		world->Init();
	*/
	renderer = Renderer(&VBO, nullptr, nullptr, screenWidth, screenHeight);
	gui.Init();
	title.Init();
	pause.Init();
	multi.Init();
}


void Display()
{
	glClearColor(1.0f, 1.0f, 1.0f, 1.0f);
	glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

	if (multi.is_open)
	{
		int vx, vy, vw, vh;
		if (GetUiViewport(screenWidth, screenHeight, vx, vy, vw, vh))
		{
			SetCoverViewport(screenWidth, screenHeight);
			multi.render_multi(vx, vy, vw, vh);
			glViewport(0, 0, screenWidth, screenHeight);
		}
	}

	else if (title.game_start == false)
	{
		int vx, vy, vw, vh;
		if (GetUiViewport(screenWidth, screenHeight, vx, vy, vw, vh))
		{
			SetCoverViewport(screenWidth, screenHeight);
			title.render_title(vx, vy, vw, vh);
			glViewport(0, 0, screenWidth, screenHeight);
		}
	}

	else if (world != nullptr && player != nullptr)					// 게임 중
	{
		// 1. 월드
		renderer.RenderWorld(world);

		// 2. 원격 플레이어 (월드 깊이 버퍼 유지 상태에서 렌더링)
		if (multiplayerPlaying)
		{
			for (Character* remote : Remotes())
			{
				if (remote == nullptr || remote == player || !world->IsChunkActive(remote->Position))
					continue;

				renderer.RenderCharacter(remote);
			}
		}

		// 3. 내 캐릭터 (1인칭 시 내부에서 깊이 버퍼 초기화)
		renderer.RenderCharacter(player);

		// 4. 화면 UI
		renderer.RenderUI(&gui, player);

		// 5. 일시정지 화면
		if (pause.go_to_pause)
		{
			int vx, vy, vw, vh;
			if (GetUiViewport(screenWidth, screenHeight, vx, vy, vw, vh))
			{
				glDisable(GL_DEPTH_TEST);
				glDisable(GL_CULL_FACE);
				pause.render_pause(vx, vy, vw, vh);
				glViewport(0, 0, screenWidth, screenHeight);
				renderer.SetupGL();
			}
		}
	}

	glutSwapBuffers();
}


void Reshape(int w, int h)
{
	screenWidth = w;
	screenHeight = h;
	if (w <= 0 || h <= 0)
		return;
	glViewport(0, 0, w, h);
	renderer.SetScreenSize(w, h);
	// 전체화면 전환이나 창 크기 변경 직후 마우스 워프로 시점 튐 방지
	if (title.game_start && !pause.go_to_pause)
	{
		nowX = w / 2;
		nowY = h / 2;
		glutWarpPointer(nowX, nowY);
		ignoreMouseSteps = 3;
	}
	glutPostRedisplay();
}

void Keyboard(unsigned char key, int x, int y)
{
	if (multi.is_open) multi.Input_keyboard(key);	// 멀티 IP 입력 화면

	else if (title.game_start == false)						// 타이틀
	{
		if (key == 27) glutLeaveMainLoop(); // ESCAPE
		else
		{
			title.Input_keyboard(key);
			if (title.game_start)							// 게임 시작 누름
			{
				EnterSingleplayer();
			}
		}
	}

	else if (pause.go_to_pause)								// 게임 중 일시정지
	{
		pause.Input_keyboard(key);
		if (pause.go_to_pause == false && pause.go_to_title == false) glutSetCursor(GLUT_CURSOR_NONE);
	}

	else													// 게임 중일 때
	{
		if (key == 27) // ESCAPE
		{
			OpenPauseMenu();
		}
		else
		{
			player->KeyboardInput(key);
			light.setPos();
		}
	}

	UpdateMenu();
	glutPostRedisplay();
}


// 60Hz 고정 시뮬레이션 스텝 수 계산
static int SimulationSteps(double elapsed, double& accumulator)
{
    constexpr double step = 1.0 / 60.0;
    if (elapsed > 0.25) elapsed = 0.25;
    accumulator += elapsed;
    int count = 0;
    while (accumulator + 1e-9 >= step) {
        accumulator -= step;
        ++count;
    }
    return count;
}

void IdleFunction()
{
    using Clock = std::chrono::steady_clock;
    static auto previous = Clock::now();
    static double accumulator = 0.0;
    const auto now = Clock::now();
    const double elapsed = std::chrono::duration<double>(now - previous).count();
    previous = now;

    // 게임 중 수신 패킷 적용 및 연결 끊김 시 오류 화면 전환
    if (multiplayerPlaying && !ProcessPackets(multiWorld)) {
        multiplayerPlaying = false;
        title.game_start = false;
        wasPlaying = false;
        left_button = false;
        right_button = false;
        pause.go_to_title = false;
        pause.go_to_pause = false;
        pause.escape = false;
        pause.select_pause_menu = 0;
        glutIdleFunc(NULL);

        // 오류 화면에 맞게 3D 화면 설정 해제와 마우스 커서 복원
        glDisable(GL_DEPTH_TEST);
        glDisable(GL_CULL_FACE);
        glutSetCursor(GLUT_CURSOR_LEFT_ARROW);
        RequestDisconnect();

        DestroyMultiWorld();
        multi.OpenError("Disconnected", true);

        glutPostRedisplay();
        return;
    }

    // 게임 중 창 포커스를 잃으면 자동으로 일시정지 메뉴 열기
    if (title.game_start && !pause.go_to_pause && !IsGameWindowFocused())
        OpenPauseMenu();

    // 싱글은 일시정지 시 멈추고, 멀티는 일시정지 중에도 물리 및 원격 갱신 유지
    const bool simulating = title.game_start && (!pause.go_to_pause || multiplayerPlaying);
    const bool acceptInput = title.game_start && !pause.go_to_pause;
    static bool wasAcceptingInput = false;

    if (simulating && wasPlaying) {
        const int midX = screenWidth / 2;
        const int midY = screenHeight / 2;

        if (!acceptInput) {
            wasAcceptingInput = false;
        }
        else if (!wasAcceptingInput) {
            // 입력 재개 직후 비동기 워프 전 마우스 이벤트로 인한 시점 튐 방지
            glutWarpPointer(midX, midY);
            nowX = midX;
            nowY = midY;
            wasAcceptingInput = true;
            ignoreMouseSteps = 3;
        }

        const int steps = SimulationSteps(elapsed, accumulator);
        if (steps > 0) {
            if (acceptInput) {
                if (ignoreMouseSteps > 0) {
                    --ignoreMouseSteps;
                }
                else {
                    player->camera.ProcessMouseMovement(nowX - midX, midY - nowY);
                }
                glutWarpPointer(midX, midY);
                nowX = midX;
                nowY = midY;
            }

            for (int i = 0; i < steps; ++i) {
                if (acceptInput)
                    player->Input();
                player->Update();
                world->SetPlayerPos(player->camera.Position);
                world->Update();

				if (multiplayerPlaying) {
					// 60Hz 고정 스텝 기준 3스텝마다(20Hz) 이동 상태 전송 확인
					if (++moveSendStep >= 3) {
						moveSendStep = 0;
						QueueMove(player);
					}

					UpdateRemotes();
				}
            }
        }
    }
    else {
        accumulator = 0.0;
        wasAcceptingInput = acceptInput;
        if (acceptInput) {
            nowX = screenWidth / 2;
            nowY = screenHeight / 2;
            glutWarpPointer(nowX, nowY);
            ignoreMouseSteps = 3;
        }
    }
    wasPlaying = simulating;
    glutPostRedisplay();
}

void SpecialKeyboard(int key, int x, int y)
{
	if (key == GLUT_KEY_F11)
	{
		glutFullScreenToggle();
		return;
	}

	if (multi.is_open) multi.Input_specialkeyboard(key); // 멀티 IP 입력 화면

	else if (title.game_start == false) title.Input_specialkeyboard(key); // 타이틀

	else if (pause.go_to_pause) pause.Input_specialkeyboard(key); // 게임 중 일시정지

	else player->SpecialKeyboardInput(key); // 게임 중

	glutPostRedisplay();
}


void Mouse(int button, int state, int x, int y)
{
	nowX = x;
	nowY = y;

	float glx = 0.0f;
	float gly = 0.0f;
	const bool hasUiCoord = ScreenToUiNdc(x, y, glx, gly);

	if (multi.is_open)
	{
		if (hasUiCoord)
			multi.Input_mouse(button, state, glx, gly);
	}

	else if (title.game_start == false)	// 타이틀
	{
		if (hasUiCoord)
			title.Input_mouse(button, state, glx, gly);

		if (title.game_start) // 게임 시작 누름
		{
			EnterSingleplayer();
		}
	}

	else if (pause.go_to_pause)	// 게임 중 일시정지
	{
		if (hasUiCoord)
			pause.Input_mouse(button, state, glx, gly);
		if (pause.go_to_pause == false && pause.go_to_title == false) glutSetCursor(GLUT_CURSOR_NONE);
	}

	else // 게임 중
	{
		if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN) left_button = true;
		if (button == GLUT_RIGHT_BUTTON && state == GLUT_DOWN) right_button = true;
		if (button == GLUT_LEFT_BUTTON && state == GLUT_UP) left_button = false;
		if (button == GLUT_RIGHT_BUTTON && state == GLUT_UP) right_button = false;

		player->MouseInput(left_button, right_button);
	}

	UpdateMenu();
	glutPostRedisplay();
}

void MouseWheel(int button, int dir, int x, int y)
{
	if (title.game_start && !pause.go_to_pause && player != nullptr)
	{
		player->MouseWheelInput(dir);
	}
}

void PassiveMotion(int x, int y)
{
	nowX = x;
	nowY = y;

	float glx = 0.0f;
	float gly = 0.0f;
	if (!ScreenToUiNdc(x, y, glx, gly))
		return;

	if (multi.is_open)
	{
		int selected = multi.select_menu;
		multi.Input_motion(glx, gly);
		if (selected == multi.select_menu)
			return;
	}
	else if (title.game_start == false)
	{
		int selected = title.select_menu;
		title.Input_motion(glx, gly);
		if (selected == title.select_menu)
			return;
	}

	else if (pause.go_to_pause) pause.Input_motion(glx, gly); // 일시정지했을 때

	glutPostRedisplay();
}


void Motion(int x, int y)
{
	nowX = x;
	nowY = y;

	if (title.game_start)
		glutPostRedisplay();
}


//glPolygonMode(GL_FRONT_AND_BACK, GL_FILL);
