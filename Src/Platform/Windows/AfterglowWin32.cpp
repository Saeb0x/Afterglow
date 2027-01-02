#include "Afterglow.h"

#define WIN32_LEAN_AND_MEAN
#define NOMINMAX
#include <windows.h>
#include <GameInput.h>
#include <xaudio2.h>
#include <wincodec.h>
#include "GL/glcorearb.h"
#include "GL/glext.h"
#include "GL/wglext.h"

#define AG_ARRAY_COUNT(array) (sizeof(array) / sizeof((array)[0]))

typedef void GameUpdateFunc(GameMemory*, Input*, Output*);
static void GameUpdateStub(GameMemory*, Input*, Output*)
{
}

typedef void GameRenderFunc(GameMemory*, DrawCommandList*);
static void GameRenderStub(GameMemory*, DrawCommandList*)
{
}

struct Win32Game
{
	const char* DLLName;
	const char* DLLTempName;
	HMODULE Module;
	FILETIME LastWriteTime;
	GameUpdateFunc* GameUpdate;
	GameRenderFunc* GameRender;
};

typedef HRESULT WINAPI GameInputCreateFunc(IGameInput**);

struct Win32Input
{
	HMODULE GameInputModule;
	IGameInput* GameInput;
	IGameInputDevice* Gamepad;
	real32 RumbleLow;
	real32 RumbleHigh;
};

typedef HRESULT WINAPI XAudio2CreateFunc(IXAudio2**, UINT32, XAUDIO2_PROCESSOR);

struct Win32Sound
{
	WAVEFORMATEX Format;
	uint8* Samples;
	uint32 Size;
};

#define AG_AUDIO_MAX_VOICES 32
#define AG_AUDIO_CHANNELS 1
#define AG_AUDIO_SAMPLE_RATE 44100
#define AG_AUDIO_BITS_PER_SAMPLE 16
struct Win32Audio
{
	HMODULE XAudio2Module;
	IXAudio2* XAudio2;
	IXAudio2MasteringVoice* MasteringVoice;
	IXAudio2SourceVoice* Voices[AG_AUDIO_MAX_VOICES];
	Win32Sound Sounds[SOUND_COUNT];
};

struct WavChunk
{
	char Name[4];
	uint32 Size;
};

struct Win32PerformanceCounter
{
	LARGE_INTEGER Frequency;
};

struct Win32Window
{
	HWND Handle;
	HDC DeviceContext;
	int32 ClientAreaWidth;
	int32 ClientAreaHeight;
	WINDOWPLACEMENT Placement;
	bool IsRunning;
	bool ReleaseInput;
	bool IsCursorLocked;
};

struct OpenGLFunctions
{
	PFNGLCLEARBUFFERFVPROC glClearBufferfv;
	PFNGLCLEARBUFFERFIPROC glClearBufferfi;
	PFNGLCREATEVERTEXARRAYSPROC glCreateVertexArrays;
	PFNGLBINDVERTEXARRAYPROC glBindVertexArray;
	PFNGLDELETEVERTEXARRAYSPROC glDeleteVertexArrays;
	PFNGLCREATEBUFFERSPROC glCreateBuffers;
	PFNGLDELETEBUFFERSPROC glDeleteBuffers;
	PFNGLNAMEDBUFFERSTORAGEPROC glNamedBufferStorage;
	PFNGLNAMEDBUFFERSUBDATAPROC glNamedBufferSubData;
	PFNGLVERTEXARRAYVERTEXBUFFERPROC glVertexArrayVertexBuffer;
	PFNGLVERTEXARRAYATTRIBFORMATPROC glVertexArrayAttribFormat;
	PFNGLVERTEXARRAYATTRIBBINDINGPROC glVertexArrayAttribBinding;
	PFNGLENABLEVERTEXARRAYATTRIBPROC glEnableVertexArrayAttrib;
	PFNGLCREATESHADERPROC glCreateShader;
	PFNGLSHADERSOURCEPROC glShaderSource;
	PFNGLCOMPILESHADERPROC glCompileShader;
	PFNGLGETSHADERIVPROC glGetShaderiv;
	PFNGLGETSHADERINFOLOGPROC glGetShaderInfoLog;
	PFNGLATTACHSHADERPROC glAttachShader;
	PFNGLDELETESHADERPROC glDeleteShader;
	PFNGLCREATEPROGRAMPROC glCreateProgram;
	PFNGLLINKPROGRAMPROC glLinkProgram;
	PFNGLUSEPROGRAMPROC glUseProgram;
	PFNGLGETPROGRAMIVPROC glGetProgramiv;
	PFNGLGETPROGRAMINFOLOGPROC glGetProgramInfoLog;
	PFNGLDELETEPROGRAMPROC glDeleteProgram;
	PFNGLCREATETEXTURESPROC glCreateTextures;
	PFNGLTEXTURESTORAGE2DPROC glTextureStorage2D;
	PFNGLTEXTURESUBIMAGE2DPROC glTextureSubImage2D;
	PFNGLBINDTEXTUREUNITPROC glBindTextureUnit;
	PFNGLTEXTUREPARAMETERIPROC glTextureParameteri;
	PFNGLPROGRAMUNIFORMMATRIX4FVPROC glProgramUniformMatrix4fv;
	PFNGLPROGRAMUNIFORM1FPROC glProgramUniform1f;
	PFNGLPROGRAMUNIFORM1IPROC glProgramUniform1i;
	PFNGLDRAWARRAYSPROC glDrawArrays;
	PFNGLVIEWPORTPROC glViewport;
	PFNGLENABLEPROC glEnable;
	PFNGLDEBUGMESSAGECALLBACKPROC glDebugMessageCallback;
	PFNGLBLENDFUNCPROC glBlendFunc;
	PFNGLPOINTSIZEPROC glPointSize;
};

struct Win32OpenGL
{
	HMODULE Module;
	HGLRC Context;
	OpenGLFunctions Functions;
};

struct Win32Image
{
	uint8* Pixels;
	uint32 Width;
	uint32 Height;
};

struct Renderer2DVertex
{
	Vector2 Position;
	Vector4 Color;
	Vector2 TextureCoordinates;
};

#define AG_RENDERER2D_MAX_POINTS 1024
#define AG_RENDERER2D_POINTS_BUFFER_MAX_VERTICES (AG_RENDERER2D_MAX_POINTS * 1)
#define AG_RENDERER2D_MAX_LINES 1024
#define AG_RENDERER2D_LINES_BUFFER_MAX_VERTICES (AG_RENDERER2D_MAX_LINES * 2)
#define AG_RENDERER2D_MAX_QUADS 4096
#define AG_RENDERER2D_QUADS_BUFFER_MAX_VERTICES (AG_RENDERER2D_MAX_QUADS * 6)
struct Win32Renderer2D
{
	GLuint VertexArray;
	GLuint Buffer;
	GLuint ShaderProgram;
	GLuint Textures[TEXTURE_COUNT];
	Matrix4 ViewProjectionMatrix;

	Renderer2DVertex PointVertices[AG_RENDERER2D_POINTS_BUFFER_MAX_VERTICES];
	uint16 PointVertexCount;

	Renderer2DVertex LineVertices[AG_RENDERER2D_LINES_BUFFER_MAX_VERTICES];
	uint16 LineVertexCount;

	Renderer2DVertex QuadVertices[AG_RENDERER2D_QUADS_BUFFER_MAX_VERTICES];
	uint16 QuadVertexCount;
	Texture QuadTextures[AG_RENDERER2D_MAX_QUADS];

	DrawCommandList DrawCommandList;
};

struct Win32Platform
{
	Win32Game Game;
	Win32Input Input;
	Win32Audio Audio;
	Win32Window Window;
	Win32PerformanceCounter PerformanceCounter;
	Win32OpenGL OpenGL;
	Win32Renderer2D Renderer2D;
};
static Win32Platform* Platform;

static void Win32InitGameInput(Win32Input* input)
{
	input->GameInputModule = LoadLibraryExA("GameInput.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if(!input->GameInputModule)
	{
		return;
	}

	GameInputCreateFunc* GameInputCreateDynamic =
		(GameInputCreateFunc*)GetProcAddress(input->GameInputModule, "GameInputCreate");
	if(!GameInputCreateDynamic)
	{
		FreeLibrary(input->GameInputModule);
		input->GameInputModule = nullptr;
		return;
	}

	HRESULT hr = GameInputCreateDynamic(&input->GameInput);
	if(FAILED(hr) || !input->GameInput)
	{
		if(input->GameInput)
		{
			input->GameInput->Release();
			input->GameInput = nullptr;
		}

		FreeLibrary(input->GameInputModule);
		input->GameInputModule = nullptr;
	}
}

static void Win32InitRawInput(HWND windowHandle)
{
	RAWINPUTDEVICE mouse = {};
	mouse.usUsagePage = 0x01;
	mouse.usUsage = 0x02;
	mouse.hwndTarget = windowHandle;

	RegisterRawInputDevices(&mouse, 1, sizeof(RAWINPUTDEVICE));
}

static void Win32InputProcess(InputState* state, bool isDown)
{
	if(state->EndedDown != isDown)
	{
		state->EndedDown = isDown;
		++state->HalfTransitionCount;
	}
}

static void Win32InputProcessMouseButton(HWND windowHandle, InputMouse* mouse, MouseButton button,
										 bool isDown)
{
	Win32InputProcess(&mouse->Buttons[button], isDown);

	if(isDown)
	{
		SetCapture(windowHandle);
	}
	else if(!mouse->Buttons[MOUSE_BUTTON_LEFT].EndedDown &&
			!mouse->Buttons[MOUSE_BUTTON_RIGHT].EndedDown &&
			!mouse->Buttons[MOUSE_BUTTON_MIDDLE].EndedDown)
	{
		ReleaseCapture();
	}
}

static Key Win32InputTranslateKey(uint32 virtualKey)
{
	if(virtualKey >= 'A' && virtualKey <= 'Z')
	{
		return ((Key)(KEY_A + (virtualKey - 'A')));
	}

	if(virtualKey >= '0' && virtualKey <= '9')
	{
		return ((Key)(KEY_0 + (virtualKey - '0')));
	}

	switch(virtualKey)
	{
		case VK_UP:
		{
			return (KEY_UP);
		}

		case VK_DOWN:
		{
			return (KEY_DOWN);
		}

		case VK_LEFT:
		{
			return (KEY_LEFT);
		}

		case VK_RIGHT:
		{
			return (KEY_RIGHT);
		}

		case VK_SPACE:
		{
			return (KEY_SPACE);
		}

		case VK_RETURN:
		{
			return (KEY_ENTER);
		}

		case VK_ESCAPE:
		{
			return (KEY_ESCAPE);
		}

		case VK_TAB:
		{
			return (KEY_TAB);
		}

		case VK_BACK:
		{
			return (KEY_BACKSPACE);
		}

		case VK_SHIFT:
		{
			return (KEY_SHIFT);
		}

		case VK_CONTROL:
		{
			return (KEY_CONTROL);
		}

		case VK_MENU:
		{
			return (KEY_ALT);
		}
	}

	return (KEY_NONE);
}

static void Win32InputSetRumble(Win32Input* input, real32 low, real32 high)
{
	if(input->Gamepad && ((input->RumbleLow != low) || (input->RumbleHigh != high)))
	{
		GameInputRumbleParams rumbleParams = {};
		rumbleParams.lowFrequency = low;
		rumbleParams.highFrequency = high;
		input->Gamepad->SetRumbleState(&rumbleParams);

		input->RumbleLow = low;
		input->RumbleHigh = high;
	}
}

static void Win32InputReset(Input* gameInput)
{
	for(uint8 key = 0; key < KEY_COUNT; ++key)
	{
		gameInput->Keyboard.Keys[key].HalfTransitionCount = 0;
	}

	for(uint8 gamepadButton = 0; gamepadButton < GAMEPAD_BUTTON_COUNT; ++gamepadButton)
	{
		gameInput->Gamepad.Buttons[gamepadButton].HalfTransitionCount = 0;
	}

	for(uint8 mouseButton = 0; mouseButton < MOUSE_BUTTON_COUNT; ++mouseButton)
	{
		gameInput->Mouse.Buttons[mouseButton].HalfTransitionCount = 0;
	}
	gameInput->Mouse.Wheel = 0.0f;
	gameInput->Mouse.Delta = {};
}

static void Win32InputReleaseGamepad(InputGamepad* gamepad)
{
	for(uint8 gamepadButton = 0; gamepadButton < GAMEPAD_BUTTON_COUNT; ++gamepadButton)
	{
		Win32InputProcess(&gamepad->Buttons[gamepadButton], false);
	}

	gamepad->LeftThumbstick = {};
	gamepad->RightThumbstick = {};
	gamepad->LeftTrigger = 0.0f;
	gamepad->RightTrigger = 0.0f;
}

static void Win32InputRelease(Input* gameInput)
{
	for(uint8 key = 0; key < KEY_COUNT; ++key)
	{
		Win32InputProcess(&gameInput->Keyboard.Keys[key], false);
	}

	Win32InputReleaseGamepad(&gameInput->Gamepad);

	for(uint8 mouseButton = 0; mouseButton < MOUSE_BUTTON_COUNT; ++mouseButton)
	{
		Win32InputProcess(&gameInput->Mouse.Buttons[mouseButton], false);
	}
	gameInput->Mouse.Wheel = 0.0f;
	gameInput->Mouse.Delta = {};
	ReleaseCapture();
}

static void Win32InputPollGamepad(Win32Input* input, Input* gameInput)
{
	if(input->GameInput)
	{
		IGameInputReading* reading;
		if(SUCCEEDED(
			   input->GameInput->GetCurrentReading(GameInputKindGamepad, input->Gamepad, &reading)))
		{
			if(!input->Gamepad)
			{
				reading->GetDevice(&input->Gamepad);
			}

			GameInputGamepadState state = {};
			reading->GetGamepadState(&state);
			reading->Release();

			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_DPAD_UP],
							  ((state.buttons & GameInputGamepadDPadUp) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_DPAD_DOWN],
							  ((state.buttons & GameInputGamepadDPadDown) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_DPAD_LEFT],
							  ((state.buttons & GameInputGamepadDPadLeft) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_DPAD_RIGHT],
							  ((state.buttons & GameInputGamepadDPadRight) != 0));

			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_A],
							  ((state.buttons & GameInputGamepadA) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_B],
							  ((state.buttons & GameInputGamepadB) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_X],
							  ((state.buttons & GameInputGamepadX) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_Y],
							  ((state.buttons & GameInputGamepadY) != 0));

			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_MENU],
							  ((state.buttons & GameInputGamepadMenu) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_VIEW],
							  ((state.buttons & GameInputGamepadView) != 0));

			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_LEFT_SHOULDER],
							  ((state.buttons & GameInputGamepadLeftShoulder) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_RIGHT_SHOULDER],
							  ((state.buttons & GameInputGamepadRightShoulder) != 0));

			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_LEFT_THUMBSTICK],
							  ((state.buttons & GameInputGamepadLeftThumbstick) != 0));
			Win32InputProcess(&gameInput->Gamepad.Buttons[GAMEPAD_BUTTON_RIGHT_THUMBSTICK],
							  ((state.buttons & GameInputGamepadRightThumbstick) != 0));

			gameInput->Gamepad.LeftThumbstick.X = state.leftThumbstickX;
			gameInput->Gamepad.LeftThumbstick.Y = state.leftThumbstickY;
			gameInput->Gamepad.RightThumbstick.X = state.rightThumbstickX;
			gameInput->Gamepad.RightThumbstick.Y = state.rightThumbstickY;
			gameInput->Gamepad.LeftTrigger = state.leftTrigger;
			gameInput->Gamepad.RightTrigger = state.rightTrigger;
		}
		else
		{
			// NOTE(saeb): The gamepad isn't or no longer connected.
			if(input->Gamepad)
			{
				input->Gamepad->Release();
				input->Gamepad = nullptr;

				Win32InputReleaseGamepad(&gameInput->Gamepad);
				input->RumbleLow = 0.0f;
				input->RumbleHigh = 0.0f;
			}
		}
	}
}

static void Win32InitAudio(Win32Audio* audio)
{
	audio->XAudio2Module = LoadLibraryExA("XAudio2_9.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
	if(!audio->XAudio2Module)
	{
		return;
	}

	XAudio2CreateFunc* XAudio2CreateDynamic =
		(XAudio2CreateFunc*)GetProcAddress(audio->XAudio2Module, "XAudio2Create");
	if(!XAudio2CreateDynamic)
	{
		FreeLibrary(audio->XAudio2Module);
		audio->XAudio2Module = nullptr;
		return;
	}

	HRESULT hr = XAudio2CreateDynamic(&audio->XAudio2, 0, XAUDIO2_USE_DEFAULT_PROCESSOR);
	if(SUCCEEDED(hr))
	{
		hr = audio->XAudio2->CreateMasteringVoice(&audio->MasteringVoice);
	}

	if(FAILED(hr))
	{
		if(audio->XAudio2)
		{
			audio->XAudio2->Release();
			audio->XAudio2 = nullptr;
		}

		audio->MasteringVoice = nullptr;

		FreeLibrary(audio->XAudio2Module);
		audio->XAudio2Module = nullptr;

		return;
	}

	WAVEFORMATEX format = {};
	format.wFormatTag = WAVE_FORMAT_PCM;
	format.nChannels = AG_AUDIO_CHANNELS;
	format.nSamplesPerSec = AG_AUDIO_SAMPLE_RATE;
	format.wBitsPerSample = AG_AUDIO_BITS_PER_SAMPLE;
	format.nBlockAlign = (AG_AUDIO_CHANNELS * AG_AUDIO_BITS_PER_SAMPLE) / 8;
	format.nAvgBytesPerSec = AG_AUDIO_SAMPLE_RATE * format.nBlockAlign;

	for(uint8 voiceIndex = 0; voiceIndex < AG_AUDIO_MAX_VOICES; ++voiceIndex)
	{
		if(FAILED(audio->XAudio2->CreateSourceVoice(&audio->Voices[voiceIndex], &format)))
		{
			audio->Voices[voiceIndex] = nullptr;
		}
	}
}

static uint8* Win32ReadEntireFile(const char* filePath, MemoryArena* arena, uint64 dataAlignment,
								  uint32* outFileSize = nullptr)
{
	HANDLE file = CreateFileA(filePath, GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING,
							  FILE_ATTRIBUTE_NORMAL | FILE_FLAG_SEQUENTIAL_SCAN, nullptr);
	if(file == INVALID_HANDLE_VALUE)
	{
		return (nullptr);
	}

	LARGE_INTEGER fileSize = {};
	if(!GetFileSizeEx(file, &fileSize) || fileSize.QuadPart <= 0)
	{
		CloseHandle(file);
		return (nullptr);
	}

	uint8* buffer = (uint8*)PushMemory(arena, (uint64)fileSize.QuadPart + 1, dataAlignment);
	if(!buffer)
	{
		CloseHandle(file);
		return (nullptr);
	}

	DWORD bytesRead = 0;
	if(!ReadFile(file, buffer, (DWORD)fileSize.QuadPart, &bytesRead, nullptr) ||
	   bytesRead != fileSize.QuadPart)
	{
		CloseHandle(file);
		return (nullptr);
	}

	CloseHandle(file);
	buffer[bytesRead] = '\0';

	if(outFileSize)
	{
		*outFileSize = bytesRead;
	}

	return (buffer);
}

static uint8* Win32FindWavChunk(uint8* file, uint32 fileSize, const char* name, uint32* outSize)
{
	uint32 offset = 12;
	while(offset + sizeof(WavChunk) <= fileSize)
	{
		WavChunk* chunk = (WavChunk*)(file + offset);
		offset += sizeof(WavChunk);

		if(chunk->Size > (fileSize - offset))
		{
			return (nullptr);
		}

		if(memcmp(chunk->Name, name, 4) == 0)
		{
			*outSize = chunk->Size;
			return (file + offset);
		}

		offset += chunk->Size + (chunk->Size & 1);
	}

	return (nullptr);
}

static bool Win32LoadSound(Win32Sound* sound, const char* soundFilePath,
						   PlatformMemory* platformMemory)
{
	*sound = {};

	uint32 fileSize = 0;
	uint8* file = Win32ReadEntireFile(soundFilePath, platformMemory, alignof(WavChunk), &fileSize);
	if(!file)
	{
		return (false);
	}

	if(fileSize < 12 || memcmp(file, "RIFF", 4) != 0 || memcmp(file + 8, "WAVE", 4) != 0)
	{
		return (false);
	}

	uint32 formatSize = 0;
	uint8* format = Win32FindWavChunk(file, fileSize, "fmt ", &formatSize);
	if(!format || formatSize < 16)
	{
		return (false);
	}
	memcpy(&sound->Format, format, 16);

	sound->Samples = Win32FindWavChunk(file, fileSize, "data", &sound->Size);
	if(!sound->Samples || sound->Size == 0)
	{
		return (false);
	}

	return (sound->Format.wFormatTag == WAVE_FORMAT_PCM &&
			sound->Format.nChannels == AG_AUDIO_CHANNELS &&
			sound->Format.nSamplesPerSec == AG_AUDIO_SAMPLE_RATE &&
			sound->Format.wBitsPerSample == AG_AUDIO_BITS_PER_SAMPLE);
}

static void Win32LoadSounds(Win32Audio* audio, PlatformMemory* platformMemory)
{
	const char* paths[SOUND_COUNT] = {};
	paths[SOUND_HIT] = "Data/Audio/hit.wav";

	for(uint32 soundIndex = 0; soundIndex < SOUND_COUNT; ++soundIndex)
	{
		if(!Win32LoadSound(&audio->Sounds[soundIndex], paths[soundIndex], platformMemory))
		{
			audio->Sounds[soundIndex] = {};
			OutputDebugStringA("[Afterglow] Audio: Failed to load a sound: ");
			OutputDebugStringA(paths[soundIndex]);
			OutputDebugStringA("\n");
		}
	}
}

static void Win32PlaySound(Win32Audio* audio, Sound id, real32 volume)
{
	if(id >= SOUND_COUNT || audio->Sounds[id].Size == 0)
	{
		return;
	}

	Win32Sound* sound = &audio->Sounds[id];

	for(uint8 voiceIndex = 0; voiceIndex < AG_AUDIO_MAX_VOICES; ++voiceIndex)
	{
		IXAudio2SourceVoice* voice = audio->Voices[voiceIndex];
		if(!voice)
		{
			continue;
		}

		XAUDIO2_VOICE_STATE state = {};
		voice->GetState(&state, XAUDIO2_VOICE_NOSAMPLESPLAYED);
		if(state.BuffersQueued > 0)
		{
			continue;
		}

		XAUDIO2_BUFFER buffer = {};
		buffer.Flags = XAUDIO2_END_OF_STREAM;
		buffer.AudioBytes = sound->Size;
		buffer.pAudioData = sound->Samples;

		voice->SetVolume(volume);
		if(SUCCEEDED(voice->SubmitSourceBuffer(&buffer)))
		{
			voice->Start();
		}

		return;
	}
}

static void* Win32GetOpenGLFunction(Win32OpenGL* opengl, const char* funcName)
{
	void* func = (void*)wglGetProcAddress(funcName);
	if(!func || ((iaddress)func == 1) || ((iaddress)func == 2) || ((iaddress)func == 3) ||
	   ((iaddress)func == -1))
	{
		if(!opengl->Module)
		{
			opengl->Module = LoadLibraryExA("Opengl32.dll", nullptr, LOAD_LIBRARY_SEARCH_SYSTEM32);
			if(!opengl->Module)
			{
				return (nullptr);
			}
		}

		func = (void*)GetProcAddress(opengl->Module, funcName);
	}

	return (func);
}

#define AG_OPENGL_FUNCTIONS_CHECK(opengl)                                                          \
	(opengl->Functions.glClearBufferfv && opengl->Functions.glClearBufferfi &&                     \
	 opengl->Functions.glCreateVertexArrays && opengl->Functions.glDeleteVertexArrays &&           \
	 opengl->Functions.glBindVertexArray && opengl->Functions.glCreateBuffers &&                   \
	 opengl->Functions.glDeleteBuffers && opengl->Functions.glNamedBufferStorage &&                \
	 opengl->Functions.glNamedBufferSubData && opengl->Functions.glVertexArrayVertexBuffer &&      \
	 opengl->Functions.glVertexArrayAttribFormat &&                                                \
	 opengl->Functions.glVertexArrayAttribBinding &&                                               \
	 opengl->Functions.glEnableVertexArrayAttrib && opengl->Functions.glCreateShader &&            \
	 opengl->Functions.glDeleteShader && opengl->Functions.glShaderSource &&                       \
	 opengl->Functions.glCompileShader && opengl->Functions.glAttachShader &&                      \
	 opengl->Functions.glGetShaderiv && opengl->Functions.glGetShaderInfoLog &&                    \
	 opengl->Functions.glCreateProgram && opengl->Functions.glDeleteProgram &&                     \
	 opengl->Functions.glLinkProgram && opengl->Functions.glUseProgram &&                          \
	 opengl->Functions.glGetProgramiv && opengl->Functions.glGetProgramInfoLog &&                  \
	 opengl->Functions.glCreateTextures && opengl->Functions.glTextureStorage2D &&                 \
	 opengl->Functions.glTextureSubImage2D && opengl->Functions.glBindTextureUnit &&               \
	 opengl->Functions.glTextureParameteri && opengl->Functions.glProgramUniformMatrix4fv &&       \
	 opengl->Functions.glProgramUniform1f && opengl->Functions.glProgramUniform1i &&               \
	 opengl->Functions.glDrawArrays && opengl->Functions.glViewport &&                             \
	 opengl->Functions.glEnable && opengl->Functions.glDebugMessageCallback &&                     \
	 opengl->Functions.glBlendFunc && opengl->Functions.glPointSize)

static bool Win32LoadOpenGLFunctions(Win32OpenGL* opengl)
{
	opengl->Functions.glClearBufferfv =
		(PFNGLCLEARBUFFERFVPROC)Win32GetOpenGLFunction(opengl, "glClearBufferfv");
	opengl->Functions.glClearBufferfi =
		(PFNGLCLEARBUFFERFIPROC)Win32GetOpenGLFunction(opengl, "glClearBufferfi");
	opengl->Functions.glCreateVertexArrays =
		(PFNGLCREATEVERTEXARRAYSPROC)Win32GetOpenGLFunction(opengl, "glCreateVertexArrays");
	opengl->Functions.glDeleteVertexArrays =
		(PFNGLDELETEVERTEXARRAYSPROC)Win32GetOpenGLFunction(opengl, "glDeleteVertexArrays");
	opengl->Functions.glBindVertexArray =
		(PFNGLBINDVERTEXARRAYPROC)Win32GetOpenGLFunction(opengl, "glBindVertexArray");
	opengl->Functions.glCreateBuffers =
		(PFNGLCREATEBUFFERSPROC)Win32GetOpenGLFunction(opengl, "glCreateBuffers");
	opengl->Functions.glDeleteBuffers =
		(PFNGLDELETEBUFFERSPROC)Win32GetOpenGLFunction(opengl, "glDeleteBuffers");
	opengl->Functions.glNamedBufferStorage =
		(PFNGLNAMEDBUFFERSTORAGEPROC)Win32GetOpenGLFunction(opengl, "glNamedBufferStorage");
	opengl->Functions.glNamedBufferSubData =
		(PFNGLNAMEDBUFFERSUBDATAPROC)Win32GetOpenGLFunction(opengl, "glNamedBufferSubData");
	opengl->Functions.glVertexArrayVertexBuffer =
		(PFNGLVERTEXARRAYVERTEXBUFFERPROC)Win32GetOpenGLFunction(opengl,
																 "glVertexArrayVertexBuffer");
	opengl->Functions.glVertexArrayAttribFormat =
		(PFNGLVERTEXARRAYATTRIBFORMATPROC)Win32GetOpenGLFunction(opengl,
																 "glVertexArrayAttribFormat");
	opengl->Functions.glVertexArrayAttribBinding =
		(PFNGLVERTEXARRAYATTRIBBINDINGPROC)Win32GetOpenGLFunction(opengl,
																  "glVertexArrayAttribBinding");
	opengl->Functions.glEnableVertexArrayAttrib =
		(PFNGLENABLEVERTEXARRAYATTRIBPROC)Win32GetOpenGLFunction(opengl,
																 "glEnableVertexArrayAttrib");
	opengl->Functions.glCreateShader =
		(PFNGLCREATESHADERPROC)Win32GetOpenGLFunction(opengl, "glCreateShader");
	opengl->Functions.glDeleteShader =
		(PFNGLDELETESHADERPROC)Win32GetOpenGLFunction(opengl, "glDeleteShader");
	opengl->Functions.glShaderSource =
		(PFNGLSHADERSOURCEPROC)Win32GetOpenGLFunction(opengl, "glShaderSource");
	opengl->Functions.glCompileShader =
		(PFNGLCOMPILESHADERPROC)Win32GetOpenGLFunction(opengl, "glCompileShader");
	opengl->Functions.glAttachShader =
		(PFNGLATTACHSHADERPROC)Win32GetOpenGLFunction(opengl, "glAttachShader");
	opengl->Functions.glGetShaderiv =
		(PFNGLGETSHADERIVPROC)Win32GetOpenGLFunction(opengl, "glGetShaderiv");
	opengl->Functions.glGetShaderInfoLog =
		(PFNGLGETSHADERINFOLOGPROC)Win32GetOpenGLFunction(opengl, "glGetShaderInfoLog");
	opengl->Functions.glCreateProgram =
		(PFNGLCREATEPROGRAMPROC)Win32GetOpenGLFunction(opengl, "glCreateProgram");
	opengl->Functions.glDeleteProgram =
		(PFNGLDELETEPROGRAMPROC)Win32GetOpenGLFunction(opengl, "glDeleteProgram");
	opengl->Functions.glLinkProgram =
		(PFNGLLINKPROGRAMPROC)Win32GetOpenGLFunction(opengl, "glLinkProgram");
	opengl->Functions.glUseProgram =
		(PFNGLUSEPROGRAMPROC)Win32GetOpenGLFunction(opengl, "glUseProgram");
	opengl->Functions.glGetProgramiv =
		(PFNGLGETPROGRAMIVPROC)Win32GetOpenGLFunction(opengl, "glGetProgramiv");
	opengl->Functions.glGetProgramInfoLog =
		(PFNGLGETPROGRAMINFOLOGPROC)Win32GetOpenGLFunction(opengl, "glGetProgramInfoLog");
	opengl->Functions.glCreateTextures =
		(PFNGLCREATETEXTURESPROC)Win32GetOpenGLFunction(opengl, "glCreateTextures");
	opengl->Functions.glTextureStorage2D =
		(PFNGLTEXTURESTORAGE2DPROC)Win32GetOpenGLFunction(opengl, "glTextureStorage2D");
	opengl->Functions.glTextureSubImage2D =
		(PFNGLTEXTURESUBIMAGE2DPROC)Win32GetOpenGLFunction(opengl, "glTextureSubImage2D");
	opengl->Functions.glBindTextureUnit =
		(PFNGLBINDTEXTUREUNITPROC)Win32GetOpenGLFunction(opengl, "glBindTextureUnit");
	opengl->Functions.glTextureParameteri =
		(PFNGLTEXTUREPARAMETERIPROC)Win32GetOpenGLFunction(opengl, "glTextureParameteri");
	opengl->Functions.glProgramUniformMatrix4fv =
		(PFNGLPROGRAMUNIFORMMATRIX4FVPROC)Win32GetOpenGLFunction(opengl,
																 "glProgramUniformMatrix4fv");
	opengl->Functions.glProgramUniform1f =
		(PFNGLPROGRAMUNIFORM1FPROC)Win32GetOpenGLFunction(opengl, "glProgramUniform1f");
	opengl->Functions.glProgramUniform1i =
		(PFNGLPROGRAMUNIFORM1IPROC)Win32GetOpenGLFunction(opengl, "glProgramUniform1i");
	opengl->Functions.glDrawArrays =
		(PFNGLDRAWARRAYSPROC)Win32GetOpenGLFunction(opengl, "glDrawArrays");
	opengl->Functions.glViewport = (PFNGLVIEWPORTPROC)Win32GetOpenGLFunction(opengl, "glViewport");
	opengl->Functions.glEnable = (PFNGLENABLEPROC)Win32GetOpenGLFunction(opengl, "glEnable");
	opengl->Functions.glDebugMessageCallback =
		(PFNGLDEBUGMESSAGECALLBACKPROC)Win32GetOpenGLFunction(opengl, "glDebugMessageCallback");
	opengl->Functions.glBlendFunc =
		(PFNGLBLENDFUNCPROC)Win32GetOpenGLFunction(opengl, "glBlendFunc");
	opengl->Functions.glPointSize =
		(PFNGLPOINTSIZEPROC)Win32GetOpenGLFunction(opengl, "glPointSize");

	return (AG_OPENGL_FUNCTIONS_CHECK(opengl));
}

#if AG_DEBUG
static void APIENTRY Win32OpenGLDebugCallback(GLenum, GLenum, GLuint, GLenum severity, GLsizei,
											  const GLchar* message, const void*)
{
	if(severity != GL_DEBUG_SEVERITY_NOTIFICATION)
	{
		OutputDebugStringA("[Afterglow] OpenGL: ");
		OutputDebugStringA(message);
		OutputDebugStringA("\n");
	}
}
#endif

static bool Win32CreateOpenGLContext(Win32Window* window, Win32OpenGL* opengl, HWND windowHandle)
{
	PIXELFORMATDESCRIPTOR desiredPixelFormat = {};
	desiredPixelFormat.nSize = sizeof(PIXELFORMATDESCRIPTOR);
	desiredPixelFormat.nVersion = 1;
	desiredPixelFormat.dwFlags = PFD_DRAW_TO_WINDOW | PFD_SUPPORT_OPENGL | PFD_DOUBLEBUFFER;
	desiredPixelFormat.iPixelType = PFD_TYPE_RGBA;
	desiredPixelFormat.cColorBits = 24;
	desiredPixelFormat.cAlphaBits = 8;
	desiredPixelFormat.cDepthBits = 24;
	desiredPixelFormat.cStencilBits = 8;

	window->DeviceContext = GetDC(windowHandle);
	if(!window->DeviceContext)
	{
		return (false);
	}

	int32 supportedPixelFormatIndex = ChoosePixelFormat(window->DeviceContext, &desiredPixelFormat);

	if(!SetPixelFormat(window->DeviceContext, supportedPixelFormatIndex, &desiredPixelFormat))
	{
		return (false);
	}

	HGLRC dummyOpenGLContext = wglCreateContext(window->DeviceContext);
	if(!wglMakeCurrent(window->DeviceContext, dummyOpenGLContext))
	{
		return (false);
	}

	PFNWGLCREATECONTEXTATTRIBSARBPROC wglCreateContextAttribsARB =
		(PFNWGLCREATECONTEXTATTRIBSARBPROC)Win32GetOpenGLFunction(opengl,
																  "wglCreateContextAttribsARB");

	wglMakeCurrent(window->DeviceContext, nullptr);
	wglDeleteContext(dummyOpenGLContext);

	if(!wglCreateContextAttribsARB)
	{
		return (false);
	}

	// clang-format off
	const int32 contextAttributes[] =
	{
		WGL_CONTEXT_MAJOR_VERSION_ARB, 4,
		WGL_CONTEXT_MINOR_VERSION_ARB, 5,
		WGL_CONTEXT_PROFILE_MASK_ARB, WGL_CONTEXT_CORE_PROFILE_BIT_ARB,
#if AG_DEBUG
		WGL_CONTEXT_FLAGS_ARB, (WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB | WGL_CONTEXT_DEBUG_BIT_ARB),
#elif AG_RELEASE
		WGL_CONTEXT_FLAGS_ARB, WGL_CONTEXT_FORWARD_COMPATIBLE_BIT_ARB,
#endif
		0
	};
	// clang-format on

	opengl->Context = wglCreateContextAttribsARB(window->DeviceContext, nullptr, contextAttributes);
	if(!wglMakeCurrent(window->DeviceContext, opengl->Context))
	{
		return (false);
	}

	PFNWGLSWAPINTERVALEXTPROC wglSwapIntervalEXT =
		(PFNWGLSWAPINTERVALEXTPROC)Win32GetOpenGLFunction(opengl, "wglSwapIntervalEXT");
	if(wglSwapIntervalEXT)
	{
		wglSwapIntervalEXT(1);
	}

	if(!Win32LoadOpenGLFunctions(opengl))
	{
		return (false);
	}

#if AG_DEBUG
	opengl->Functions.glEnable(GL_DEBUG_OUTPUT_SYNCHRONOUS);
	opengl->Functions.glDebugMessageCallback(Win32OpenGLDebugCallback, nullptr);
#endif

	return (true);
}

static bool Win32LoadImage(Win32Image* image, const wchar_t* imagePath, MemoryArena* arena)
{
	*image = {};

	IWICImagingFactory* factory = nullptr;
	IWICBitmapDecoder* decoder = nullptr;
	IWICBitmapFrameDecode* frame = nullptr;
	IWICFormatConverter* converter = nullptr;

	HRESULT hr = CoCreateInstance(CLSID_WICImagingFactory, nullptr, CLSCTX_INPROC_SERVER,
								  IID_PPV_ARGS(&factory));
	if(SUCCEEDED(hr))
	{
		hr = factory->CreateDecoderFromFilename(imagePath, nullptr, GENERIC_READ,
												WICDecodeMetadataCacheOnDemand, &decoder);
	}

	if(SUCCEEDED(hr))
	{
		hr = decoder->GetFrame(0, &frame);
	}

	if(SUCCEEDED(hr))
	{
		hr = factory->CreateFormatConverter(&converter);
	}

	if(SUCCEEDED(hr))
	{
		hr = converter->Initialize(frame, GUID_WICPixelFormat32bppRGBA, WICBitmapDitherTypeNone,
								   nullptr, 0.0, WICBitmapPaletteTypeCustom);
	}

	if(SUCCEEDED(hr))
	{
		hr = converter->GetSize(&image->Width, &image->Height);
	}

	if(SUCCEEDED(hr))
	{
		uint64 size = (uint64)image->Width * image->Height * 4;
		image->Pixels = (uint8*)PushMemory(arena, size, alignof(uint32));
		if(image->Pixels)
		{
			hr = converter->CopyPixels(nullptr, image->Width * 4, (UINT)size, image->Pixels);
		}
		else
		{
			hr = E_OUTOFMEMORY;
		}
	}

	if(converter)
	{
		converter->Release();
	}

	if(frame)
	{
		frame->Release();
	}

	if(decoder)
	{
		decoder->Release();
	}

	if(factory)
	{
		factory->Release();
	}

	return (SUCCEEDED(hr));
}

static GLuint Win32OpenGLCreateTexture(Win32OpenGL* opengl, const void* pixels, uint32 width,
									   uint32 height)
{
	GLuint texture = 0;
	opengl->Functions.glCreateTextures(GL_TEXTURE_2D, 1, &texture);
	opengl->Functions.glTextureStorage2D(texture, 1, GL_RGBA8, width, height);
	opengl->Functions.glTextureSubImage2D(texture, 0, 0, 0, width, height, GL_RGBA,
										  GL_UNSIGNED_BYTE, pixels);
	opengl->Functions.glTextureParameteri(texture, GL_TEXTURE_MIN_FILTER, GL_LINEAR);
	opengl->Functions.glTextureParameteri(texture, GL_TEXTURE_MAG_FILTER, GL_LINEAR);
	opengl->Functions.glTextureParameteri(texture, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_EDGE);
	opengl->Functions.glTextureParameteri(texture, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_EDGE);

	return (texture);
}

static GLuint Win32CreateTexture(Win32OpenGL* opengl, const wchar_t* path,
								 PlatformMemory* platformMemory)
{
	GLuint texture = 0;

	MemorySnapshot imageMemory = SnapshotMemory(platformMemory);

	Win32Image image;
	if(Win32LoadImage(&image, path, platformMemory))
	{
		texture = Win32OpenGLCreateTexture(opengl, image.Pixels, image.Width, image.Height);
	}

	EndSnapshotMemory(&imageMemory);

	return (texture);
}

static void Win32LoadTextures(Win32Renderer2D* renderer2d, Win32OpenGL* opengl,
							  PlatformMemory* platformMemory)
{
	const wchar_t* paths[TEXTURE_COUNT] = {};
	paths[TEXTURE_SMILEY] = L"Data/Images/smiley.png";

	for(uint32 textureIndex = TEXTURE_WHITE + 1; textureIndex < TEXTURE_COUNT; ++textureIndex)
	{
		if(!paths[textureIndex])
		{
			renderer2d->Textures[textureIndex] = renderer2d->Textures[TEXTURE_WHITE];
			continue;
		}

		GLuint texture = Win32CreateTexture(opengl, paths[textureIndex], platformMemory);
		if(!texture)
		{
			texture = renderer2d->Textures[TEXTURE_WHITE];
			OutputDebugStringA("[Afterglow] Renderer: Failed to load a texture: ");
			OutputDebugStringW(paths[textureIndex]);
			OutputDebugStringA("\n");
		}

		renderer2d->Textures[textureIndex] = texture;
	}
}

static void Win32LoadFont(Win32Renderer2D* renderer2d, Win32OpenGL* opengl, const char* fontPath,
						  const char* fontTypefaceName, uint8 characterEmHeight)
{
	if(!AddFontResourceExA(fontPath, FR_PRIVATE, nullptr))
	{
		return;
	}

	HFONT logicalFont = CreateFontA(-characterEmHeight, 0, 0, 0, 0, 0, 0, 0, DEFAULT_CHARSET, 0, 0,
									ANTIALIASED_QUALITY, 0, fontTypefaceName);
	HDC deviceContext = CreateCompatibleDC(nullptr);
	HGDIOBJ oldLogicalFont = SelectObject(deviceContext, logicalFont);

	char currentFontTypefaceName[64] = {};
	GetTextFaceA(deviceContext, sizeof(currentFontTypefaceName), currentFontTypefaceName);
	if(lstrcmpiA(currentFontTypefaceName, fontTypefaceName) != 0)
	{
		SelectObject(deviceContext, oldLogicalFont);
		DeleteDC(deviceContext);
		DeleteObject(logicalFont);
		return;
	}

	TEXTMETRICA metrics = {};
	GetTextMetricsA(deviceContext, &metrics);

	ABC widths[AG_FONT_LETTER_COUNT] = {};
	GetCharABCWidthsA(deviceContext, AG_FONT_FIRST_LETTER,
					  (AG_FONT_FIRST_LETTER + AG_FONT_LETTER_COUNT - 1), widths);

	Font* font = &renderer2d->DrawCommandList.Font;
	int32 furthestLeft = 0;
	int32 furthestRight = 0;
	for(uint32 i = 0; i < AG_FONT_LETTER_COUNT; ++i)
	{
		int32 left = widths[i].abcA;
		int32 right = left + (int32)widths[i].abcB;
		font->Advances[i] = right + widths[i].abcC;

		if(left < furthestLeft)
		{
			furthestLeft = left;
		}

		if(right > furthestRight)
		{
			furthestRight = right;
		}
	}

	font->Margin = AG_FONT_BOX_GAP - furthestLeft;
	font->BoxWidth = font->Margin + furthestRight + AG_FONT_BOX_GAP;
	font->BoxHeight = metrics.tmHeight;
	int32 imageWidth = font->BoxWidth * AG_FONT_COLUMNS;
	int32 imageHeight = font->BoxHeight * AG_FONT_ROWS;

	BITMAPINFO bitmapInfo = {};
	bitmapInfo.bmiHeader.biSize = sizeof(BITMAPINFOHEADER);
	bitmapInfo.bmiHeader.biWidth = imageWidth;
	bitmapInfo.bmiHeader.biHeight = -imageHeight;
	bitmapInfo.bmiHeader.biPlanes = 1;
	bitmapInfo.bmiHeader.biBitCount = 32;
	bitmapInfo.bmiHeader.biCompression = BI_RGB;

	uint32* pixels = nullptr;
	HBITMAP bitmap =
		CreateDIBSection(deviceContext, &bitmapInfo, DIB_RGB_COLORS, (void**)&pixels, nullptr, 0);

	if(bitmap)
	{
		HGDIOBJ oldBitmap = SelectObject(deviceContext, bitmap);

		SetTextColor(deviceContext, RGB(255, 255, 255));
		SetBkColor(deviceContext, RGB(0, 0, 0));

		for(uint32 i = 0; i < AG_FONT_LETTER_COUNT; ++i)
		{
			char letter = (char)(AG_FONT_FIRST_LETTER + i);
			uint32 column = i % AG_FONT_COLUMNS;
			uint32 row = i / AG_FONT_COLUMNS;

			TextOutA(deviceContext, ((column * font->BoxWidth) + font->Margin),
					 (row * font->BoxHeight), &letter, 1);
		}

		GdiFlush();

		for(int32 i = 0; i < (imageWidth * imageHeight); ++i)
		{
			uint32 brightness = pixels[i] & 0xFF;
			pixels[i] = (brightness << 24) | 0x00FFFFFF;
		}

		renderer2d->Textures[TEXTURE_FONT] =
			Win32OpenGLCreateTexture(opengl, pixels, imageWidth, imageHeight);

		SelectObject(deviceContext, oldBitmap);
		DeleteObject(bitmap);
	}

	SelectObject(deviceContext, oldLogicalFont);
	DeleteDC(deviceContext);
	DeleteObject(logicalFont);
}

static GLuint Win32OpenGLCompileShader(Win32OpenGL* opengl, GLenum type, const char* source)
{
	GLuint shader = opengl->Functions.glCreateShader(type);
	opengl->Functions.glShaderSource(shader, 1, &source, nullptr);
	opengl->Functions.glCompileShader(shader);

	GLint compileStatus = 0;
	opengl->Functions.glGetShaderiv(shader, GL_COMPILE_STATUS, &compileStatus);
	if(!compileStatus)
	{
		char log[1024] = {};
		opengl->Functions.glGetShaderInfoLog(shader, sizeof(log), nullptr, log);
		OutputDebugStringA("[Afterglow] OpenGL: Shader failed to compile:\n");
		OutputDebugStringA(log);

		opengl->Functions.glDeleteShader(shader);
		return (0);
	}

	return (shader);
}

static bool Win32CreateRenderer2D(Win32Renderer2D* renderer2d, Win32OpenGL* opengl,
								  Win32Window* window, PlatformMemory* platformMemory)
{
	opengl->Functions.glCreateBuffers(1, &renderer2d->Buffer);
	if(renderer2d->Buffer == 0)
	{
		return (false);
	}

	opengl->Functions.glNamedBufferStorage(
		renderer2d->Buffer,
		((AG_RENDERER2D_POINTS_BUFFER_MAX_VERTICES + AG_RENDERER2D_LINES_BUFFER_MAX_VERTICES +
		  AG_RENDERER2D_QUADS_BUFFER_MAX_VERTICES) *
		 sizeof(Renderer2DVertex)),
		nullptr, GL_DYNAMIC_STORAGE_BIT);

	opengl->Functions.glCreateVertexArrays(1, &renderer2d->VertexArray);
	if(renderer2d->VertexArray == 0)
	{
		return (false);
	}

	opengl->Functions.glVertexArrayVertexBuffer(renderer2d->VertexArray, 0, renderer2d->Buffer, 0,
												sizeof(Renderer2DVertex));

	opengl->Functions.glVertexArrayAttribFormat(renderer2d->VertexArray, 0, 2, GL_FLOAT, GL_FALSE,
												offsetof(Renderer2DVertex, Position));
	opengl->Functions.glVertexArrayAttribBinding(renderer2d->VertexArray, 0, 0);
	opengl->Functions.glEnableVertexArrayAttrib(renderer2d->VertexArray, 0);

	opengl->Functions.glVertexArrayAttribFormat(renderer2d->VertexArray, 1, 4, GL_FLOAT, GL_FALSE,
												offsetof(Renderer2DVertex, Color));
	opengl->Functions.glVertexArrayAttribBinding(renderer2d->VertexArray, 1, 0);
	opengl->Functions.glEnableVertexArrayAttrib(renderer2d->VertexArray, 1);

	opengl->Functions.glVertexArrayAttribFormat(renderer2d->VertexArray, 2, 2, GL_FLOAT, GL_FALSE,
												offsetof(Renderer2DVertex, TextureCoordinates));
	opengl->Functions.glVertexArrayAttribBinding(renderer2d->VertexArray, 2, 0);
	opengl->Functions.glEnableVertexArrayAttrib(renderer2d->VertexArray, 2);

	uint32 whitePixel = 0xFFFFFFFF;
	renderer2d->Textures[TEXTURE_WHITE] = Win32OpenGLCreateTexture(opengl, &whitePixel, 1, 1);

	MemorySnapshot shadersMemory = SnapshotMemory(platformMemory);

	char* vertexShaderSource = (char*)Win32ReadEntireFile("Data/Shaders/renderer2d_vertex.glsl",
														  platformMemory, alignof(char));
	char* fragmentShaderSource = (char*)Win32ReadEntireFile("Data/Shaders/renderer2d_fragment.glsl",
															platformMemory, alignof(char));

	if(!vertexShaderSource || !fragmentShaderSource)
	{
		OutputDebugStringA("[Afterglow] Failed to read the shader files.\n");
		EndSnapshotMemory(&shadersMemory);
		return (false);
	}

	GLuint vertexShader = Win32OpenGLCompileShader(opengl, GL_VERTEX_SHADER, vertexShaderSource);
	GLuint fragmentShader =
		Win32OpenGLCompileShader(opengl, GL_FRAGMENT_SHADER, fragmentShaderSource);
	EndSnapshotMemory(&shadersMemory);

	if(!vertexShader || !fragmentShader)
	{
		opengl->Functions.glDeleteShader(vertexShader);
		opengl->Functions.glDeleteShader(fragmentShader);

		return (false);
	}

	renderer2d->ShaderProgram = opengl->Functions.glCreateProgram();
	if(!renderer2d->ShaderProgram)
	{
		opengl->Functions.glDeleteShader(vertexShader);
		opengl->Functions.glDeleteShader(fragmentShader);

		return (false);
	}

	opengl->Functions.glAttachShader(renderer2d->ShaderProgram, vertexShader);
	opengl->Functions.glAttachShader(renderer2d->ShaderProgram, fragmentShader);
	opengl->Functions.glLinkProgram(renderer2d->ShaderProgram);

	opengl->Functions.glDeleteShader(vertexShader);
	opengl->Functions.glDeleteShader(fragmentShader);

	GLint linkStatus = 0;
	opengl->Functions.glGetProgramiv(renderer2d->ShaderProgram, GL_LINK_STATUS, &linkStatus);
	if(!linkStatus)
	{
		char log[1024] = {};
		opengl->Functions.glGetProgramInfoLog(renderer2d->ShaderProgram, sizeof(log), nullptr, log);
		OutputDebugStringA("[Afterglow] OpenGL: Shader program failed to link:\n");
		OutputDebugStringA(log);

		return (false);
	}

	renderer2d->ViewProjectionMatrix = OrthographicMatrix(
		0.0f, 0.0f, (real32)window->ClientAreaHeight, (real32)window->ClientAreaWidth, 0.0f, 1.0f);
	opengl->Functions.glProgramUniformMatrix4fv(renderer2d->ShaderProgram, 0, 1, GL_FALSE,
												renderer2d->ViewProjectionMatrix.Data);

	return (true);
}

static void Win32BeginFrame(Win32OpenGL* opengl)
{
	Vector4 clearColor = { { { 0.25f, 0.2f, 0.2f, 1.0f } } };
	opengl->Functions.glClearBufferfv(GL_COLOR, 0, clearColor.Data);
	opengl->Functions.glClearBufferfi(GL_DEPTH_STENCIL, 0, 1.0f, 0);
}

static void Win32EndFrame(Win32Window* window)
{
	SwapBuffers(window->DeviceContext);
}

static void Win32BeginRenderer2D(Win32Renderer2D* renderer2d)
{
	renderer2d->PointVertexCount = 0;
	renderer2d->LineVertexCount = 0;
	renderer2d->QuadVertexCount = 0;
	renderer2d->DrawCommandList.Count = 0;
}

static void Win32EndRenderer2D(Win32Renderer2D* renderer2d, Win32OpenGL* opengl)
{
	if(renderer2d->DrawCommandList.Count > 0)
	{
		for(uint16 i = 0; i < renderer2d->DrawCommandList.Count; ++i)
		{
			DrawCommand& command = renderer2d->DrawCommandList.Commands[i];
			switch(command.Primitive)
			{
				case DRAW_COMMAND_PRIMITIVE_POINT:
				{
					if(renderer2d->PointVertexCount + 1 > AG_RENDERER2D_POINTS_BUFFER_MAX_VERTICES)
					{
						break;
					}

					Renderer2DVertex vertex = {};
					vertex.Position = command.Data.Point.Position;
					vertex.Color = command.Data.Point.Color;

					renderer2d->PointVertices[renderer2d->PointVertexCount++] = vertex;

					break;
				}

				case DRAW_COMMAND_PRIMITIVE_LINE:
				{
					if(renderer2d->LineVertexCount + 2 > AG_RENDERER2D_LINES_BUFFER_MAX_VERTICES)
					{
						break;
					}

					Renderer2DVertex vertices[2] = {};
					vertices[0].Position = command.Data.Line.Positions[0];
					vertices[0].Color = command.Data.Line.Color;
					vertices[1].Position = command.Data.Line.Positions[1];
					vertices[1].Color = command.Data.Line.Color;

					for(uint8 j = 0; j < 2; ++j)
					{
						renderer2d->LineVertices[renderer2d->LineVertexCount++] = vertices[j];
					}

					break;
				}

				case DRAW_COMMAND_PRIMITIVE_QUAD:
				{
					if(renderer2d->QuadVertexCount + 6 > AG_RENDERER2D_QUADS_BUFFER_MAX_VERTICES)
					{
						break;
					}

					Texture texture = command.Data.Quad.TextureID;
					if(texture >= TEXTURE_COUNT)
					{
						texture = TEXTURE_WHITE;
					}
					renderer2d->QuadTextures[renderer2d->QuadVertexCount / 6] = texture;

					real32 left = command.Data.Quad.Position.X;
					real32 top = command.Data.Quad.Position.Y;
					real32 right = left + command.Data.Quad.Size.X;
					real32 bottom = top + command.Data.Quad.Size.Y;

					// clang-format off
					Vector2 positions[6] = {
						{ { { left, top } } }, { { { right, top } } }, { { { left, bottom } } },
						{ { { right, top } } }, { { { right, bottom } } }, { { { left, bottom } } }
					};
					// clang-format on

					Vector2 uvStart = command.Data.Quad.TextureStart;
					Vector2 uvEnd = command.Data.Quad.TextureEnd;

					// clang-format off
					Vector2 textureCoordinates[6] = {
						{ { { uvStart.X, uvStart.Y } } }, { { { uvEnd.X, uvStart.Y } } }, { { { uvStart.X, uvEnd.Y } } },
						{ { { uvEnd.X, uvStart.Y } } }, { { { uvEnd.X, uvEnd.Y } } }, { { { uvStart.X, uvEnd.Y } } }
					};
					// clang-format on

					for(uint8 j = 0; j < 6; ++j)
					{
						Renderer2DVertex* vertex =
							&renderer2d->QuadVertices[renderer2d->QuadVertexCount++];
						vertex->Position = positions[j];
						vertex->Color = command.Data.Quad.Color;
						vertex->TextureCoordinates = textureCoordinates[j];
					}

					break;
				}
			}
		}

		if(renderer2d->PointVertexCount > 0)
		{
			opengl->Functions.glNamedBufferSubData(
				renderer2d->Buffer, 0, renderer2d->PointVertexCount * sizeof(Renderer2DVertex),
				renderer2d->PointVertices);
		}

		if(renderer2d->LineVertexCount > 0)
		{
			opengl->Functions.glNamedBufferSubData(
				renderer2d->Buffer, renderer2d->PointVertexCount * sizeof(Renderer2DVertex),
				renderer2d->LineVertexCount * sizeof(Renderer2DVertex), renderer2d->LineVertices);
		}

		if(renderer2d->QuadVertexCount > 0)
		{
			opengl->Functions.glNamedBufferSubData(
				renderer2d->Buffer,
				(renderer2d->PointVertexCount + renderer2d->LineVertexCount) *
					sizeof(Renderer2DVertex),
				renderer2d->QuadVertexCount * sizeof(Renderer2DVertex), renderer2d->QuadVertices);
		}

		opengl->Functions.glBindVertexArray(renderer2d->VertexArray);
		opengl->Functions.glUseProgram(renderer2d->ShaderProgram);
		opengl->Functions.glEnable(GL_BLEND);
		opengl->Functions.glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
		opengl->Functions.glPointSize(6.0f);

		if(renderer2d->QuadVertexCount > 0)
		{
			uint32 firstQuadVertex = renderer2d->PointVertexCount + renderer2d->LineVertexCount;
			uint32 quadCount = renderer2d->QuadVertexCount / 6;
			uint32 start = 0;
			while(start < quadCount)
			{
				Texture texture = renderer2d->QuadTextures[start];

				uint32 end = start + 1;
				while(end < quadCount && renderer2d->QuadTextures[end] == texture)
				{
					++end;
				}

				opengl->Functions.glBindTextureUnit(0, renderer2d->Textures[texture]);
				opengl->Functions.glDrawArrays(GL_TRIANGLES, firstQuadVertex + start * 6,
											   (end - start) * 6);

				start = end;
			}
		}

		opengl->Functions.glBindTextureUnit(0, renderer2d->Textures[TEXTURE_WHITE]);

		if(renderer2d->LineVertexCount > 0)
		{
			opengl->Functions.glDrawArrays(GL_LINES, renderer2d->PointVertexCount,
										   renderer2d->LineVertexCount);
		}

		if(renderer2d->PointVertexCount > 0)
		{
			opengl->Functions.glDrawArrays(GL_POINTS, 0, renderer2d->PointVertexCount);
		}
	}
}

static void Win32ToggleFullscreen(Win32Window* window)
{
	DWORD style = (DWORD)GetWindowLongPtrA(window->Handle, GWL_STYLE);
	if(style & WS_OVERLAPPEDWINDOW)
	{
		MONITORINFO monitor = {};
		monitor.cbSize = sizeof(MONITORINFO);
		window->Placement.length = sizeof(WINDOWPLACEMENT);

		if(GetWindowPlacement(window->Handle, &window->Placement) &&
		   GetMonitorInfoA(MonitorFromWindow(window->Handle, MONITOR_DEFAULTTOPRIMARY), &monitor))
		{
			RECT rect = monitor.rcMonitor;
			SetWindowLongPtrA(window->Handle, GWL_STYLE, style & ~WS_OVERLAPPEDWINDOW);
			SetWindowPos(window->Handle, HWND_TOP, rect.left, rect.top, (rect.right - rect.left),
						 (rect.bottom - rect.top), SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
		}
	}
	else
	{
		SetWindowLongPtrA(window->Handle, GWL_STYLE, style | WS_OVERLAPPEDWINDOW);
		SetWindowPlacement(window->Handle, &window->Placement);
		SetWindowPos(window->Handle, nullptr, 0, 0, 0, 0,
					 SWP_NOMOVE | SWP_NOSIZE | SWP_NOZORDER | SWP_NOOWNERZORDER | SWP_FRAMECHANGED);
	}
}

static void Win32SetCursorLock(Win32Window* window, bool lock)
{
	if(lock)
	{
		RECT rect;
		GetClientRect(window->Handle, &rect);
		MapWindowPoints(window->Handle, nullptr, (POINT*)&rect, 2);
		ClipCursor(&rect);

		if(!window->IsCursorLocked)
		{
			ShowCursor(FALSE);
		}
	}
	else if(window->IsCursorLocked)
	{
		ClipCursor(nullptr);
		ShowCursor(TRUE);
	}

	window->IsCursorLocked = lock;
}

static LRESULT CALLBACK Win32WindowProcedure(HWND windowHandle, UINT message, WPARAM wParam,
											 LPARAM lParam)
{
	switch(message)
	{
		case WM_CREATE:
		{
			if(!Win32CreateOpenGLContext(&Platform->Window, &Platform->OpenGL, windowHandle))
			{
				return (-1);
			}

			Platform->OpenGL.Functions.glViewport(0, 0, Platform->Window.ClientAreaWidth,
												  Platform->Window.ClientAreaHeight);

			return (0);
		}

		case WM_CLOSE:
		{
			PostQuitMessage(0);

			return (0);
		}

		case WM_SIZE:
		{
			if((wParam != SIZE_MINIMIZED) && (Platform->Window.ClientAreaWidth != LOWORD(lParam) ||
											  Platform->Window.ClientAreaHeight != HIWORD(lParam)))
			{
				Platform->Window.ClientAreaWidth = LOWORD(lParam);
				Platform->Window.ClientAreaHeight = HIWORD(lParam);

				Platform->OpenGL.Functions.glViewport(0, 0, Platform->Window.ClientAreaWidth,
													  Platform->Window.ClientAreaHeight);
				Platform->Renderer2D.ViewProjectionMatrix =
					OrthographicMatrix(0.0f, 0.0f, (real32)Platform->Window.ClientAreaHeight,
									   (real32)Platform->Window.ClientAreaWidth, 0.0f, 1.0f);
				Platform->OpenGL.Functions.glProgramUniformMatrix4fv(
					Platform->Renderer2D.ShaderProgram, 0, 1, GL_FALSE,
					Platform->Renderer2D.ViewProjectionMatrix.Data);
			}

			return (0);
		}

		case WM_KILLFOCUS:
		case WM_ENTERSIZEMOVE:
		{
			Platform->Window.ReleaseInput = true;
			Win32SetCursorLock(&Platform->Window, false);
			Win32InputSetRumble(&Platform->Input, 0.0f, 0.0f);

			return (0);
		}
	}

	return (DefWindowProcA(windowHandle, message, wParam, lParam));
}

static bool Win32CreateWindow(Win32Window* window, HINSTANCE instance, const char* title,
							  int32 width, int32 height)
{
	window->ClientAreaWidth = width;
	window->ClientAreaHeight = height;

	WNDCLASSEXA windowClass = {};
	windowClass.cbSize = sizeof(WNDCLASSEXA);
	windowClass.style = CS_OWNDC | CS_HREDRAW | CS_VREDRAW;
	windowClass.lpfnWndProc = Win32WindowProcedure;
	windowClass.hInstance = instance;
	windowClass.hCursor = LoadCursorA(nullptr, IDC_ARROW);
	windowClass.lpszClassName = "AfterglowWindowClass";

	if(!RegisterClassExA(&windowClass))
	{
		return (false);
	}

	RECT rect = {};
	rect.right = window->ClientAreaWidth;
	rect.bottom = window->ClientAreaHeight;

	DWORD style = WS_OVERLAPPEDWINDOW;

	AdjustWindowRect(&rect, style, FALSE);

	window->Handle = CreateWindowExA(0, "AfterglowWindowClass", title, style, CW_USEDEFAULT,
									 CW_USEDEFAULT, (rect.right - rect.left),
									 (rect.bottom - rect.top), nullptr, nullptr, instance, nullptr);
	if(!window->Handle)
	{
		return (false);
	}

	return (true);
}

static bool Win32CheckGameDLL(Win32Game* game)
{
	WIN32_FILE_ATTRIBUTE_DATA gameDLLFileData = {};
	if(!GetFileAttributesExA(game->DLLName, GetFileExInfoStandard, &gameDLLFileData))
	{
		return (false);
	}

	return (CompareFileTime(&game->LastWriteTime, &gameDLLFileData.ftLastWriteTime) != 0);
}

static void Win32UnloadGame(Win32Game* game)
{
	if(game->Module)
	{
		FreeLibrary(game->Module);
		game->Module = nullptr;
	}

	game->GameUpdate = GameUpdateStub;
	game->GameRender = GameRenderStub;
}

static void Win32LoadGame(Win32Game* game)
{
	WIN32_FILE_ATTRIBUTE_DATA gameDLLFileData = {};
	if(!GetFileAttributesExA(game->DLLName, GetFileExInfoStandard, &gameDLLFileData))
	{
		return;
	}

	if(CopyFileA(game->DLLName, game->DLLTempName, FALSE))
	{
		game->LastWriteTime = gameDLLFileData.ftLastWriteTime;
	}

	game->Module = LoadLibraryA(game->DLLTempName);
	if(game->Module)
	{
		game->GameUpdate = (GameUpdateFunc*)GetProcAddress(game->Module, "GameUpdate");
		game->GameRender = (GameRenderFunc*)GetProcAddress(game->Module, "GameRender");
	}

	if(!game->GameUpdate || !game->GameRender)
	{
		OutputDebugStringA("[Afterglow] The game DLL is missing GameUpdate or GameRender.\n");
		Win32UnloadGame(game);
	}
}

static void Win32ProcessPendingMessages(Win32Window* window, Input* gameInput)
{
	MSG message;
	while(PeekMessageA(&message, nullptr, 0, 0, PM_REMOVE))
	{
		switch(message.message)
		{
			case WM_QUIT:
			{
				window->IsRunning = false;
				break;
			}

			case WM_SYSKEYUP:
			case WM_SYSKEYDOWN:
			case WM_KEYDOWN:
			case WM_KEYUP:
			{
				uint32 virtualKey = (uint32)message.wParam;
				Key key = Win32InputTranslateKey(virtualKey);

				if(key != KEY_NONE)
				{
					bool isDown = (message.lParam & (1u << 31)) == 0;
					Win32InputProcess(&gameInput->Keyboard.Keys[key], isDown);
				}

				bool altKeyWasDown = (message.lParam & (1 << 29)) != 0;
				if((virtualKey == VK_F4) && altKeyWasDown)
				{
					window->IsRunning = false;
					break;
				}

				bool wasDown = (message.lParam & (1 << 30)) != 0;
				if(virtualKey == VK_F11 && !wasDown)
				{
					Win32ToggleFullscreen(window);
				}

				break;
			}

			case WM_MOUSEMOVE:
			{
				gameInput->Mouse.Position.X = (real32)(int16)LOWORD(message.lParam);
				gameInput->Mouse.Position.Y = (real32)(int16)HIWORD(message.lParam);

				break;
			}

			case WM_LBUTTONDOWN:
			case WM_LBUTTONUP:
			{
				Win32InputProcessMouseButton(window->Handle, &gameInput->Mouse, MOUSE_BUTTON_LEFT,
											 (message.message == WM_LBUTTONDOWN));

				break;
			}

			case WM_RBUTTONDOWN:
			case WM_RBUTTONUP:
			{
				Win32InputProcessMouseButton(window->Handle, &gameInput->Mouse, MOUSE_BUTTON_RIGHT,
											 (message.message == WM_RBUTTONDOWN));

				break;
			}

			case WM_MBUTTONDOWN:
			case WM_MBUTTONUP:
			{
				Win32InputProcessMouseButton(window->Handle, &gameInput->Mouse, MOUSE_BUTTON_MIDDLE,
											 (message.message == WM_MBUTTONDOWN));

				break;
			}

			case WM_MOUSEWHEEL:
			{
				gameInput->Mouse.Wheel +=
					(real32)GET_WHEEL_DELTA_WPARAM(message.wParam) / (real32)WHEEL_DELTA;

				break;
			}

			case WM_INPUT:
			{
				RAWINPUT raw = {};
				UINT size = sizeof(RAWINPUT);
				if((GetRawInputData((HRAWINPUT)message.lParam, RID_INPUT, &raw, &size,
									sizeof(RAWINPUTHEADER)) != (UINT)-1) &&
				   (raw.header.dwType == RIM_TYPEMOUSE) &&
				   ((raw.data.mouse.usFlags & MOUSE_MOVE_ABSOLUTE) == 0))
				{
					gameInput->Mouse.Delta.X += (real32)raw.data.mouse.lLastX;
					gameInput->Mouse.Delta.Y += (real32)raw.data.mouse.lLastY;
				}

				DispatchMessageA(&message);

				break;
			}

			default:
			{
				TranslateMessage(&message);
				DispatchMessageA(&message);

				break;
			}
		}
	}
}

static void Win32SetWorkingDirectory()
{
	char path[MAX_PATH] = {};
	DWORD length = GetModuleFileNameA(nullptr, path, MAX_PATH);
	while((length > 0) && (path[length - 1] != '\\'))
	{
		--length;
	}
	path[length] = '\0';

	SetCurrentDirectoryA(path);
}

int WINAPI WinMain(HINSTANCE instance, HINSTANCE, PSTR, int)
{
	Win32SetWorkingDirectory();

	CoInitializeEx(nullptr, COINIT_MULTITHREADED);

	LPVOID memoryBaseAddress =
		VirtualAlloc(0, AG_GIGABYTES(1), MEM_RESERVE | MEM_COMMIT, PAGE_READWRITE);
	if(!memoryBaseAddress)
	{
		MessageBoxA(nullptr, "You need at least 1GB of RAM to run this game.", "Afterglow",
					MB_TOPMOST | MB_OK | MB_ICONERROR);
		return (-1);
	}

	PlatformMemory platformMemory;
	GameMemory gameMemory;
	InitializeMemory(&platformMemory, memoryBaseAddress, AG_MEGABYTES(16));
	InitializeMemory(&gameMemory, (void*)((uaddress)memoryBaseAddress + platformMemory.Size),
					 AG_MEGABYTES(1008));

	Platform =
		(Win32Platform*)PushMemory(&platformMemory, sizeof(Win32Platform), alignof(Win32Platform));

	Platform->Game.DLLName = "AfterglowGame.dll";
	Platform->Game.DLLTempName = "AfterglowGameTemp.dll";
	Win32UnloadGame(&Platform->Game);

	Win32InitGameInput(&Platform->Input);
	Win32InitAudio(&Platform->Audio);

	Win32LoadSounds(&Platform->Audio, &platformMemory);

	QueryPerformanceFrequency(&Platform->PerformanceCounter.Frequency);

	if(!Win32CreateWindow(&Platform->Window, instance, "Afterglow", 1280, 720) ||
	   !Win32CreateRenderer2D(&Platform->Renderer2D, &Platform->OpenGL, &Platform->Window,
							  &platformMemory))
	{
		MessageBoxA(nullptr,
					"Failed to start the renderer. Make sure your graphics driver is up to date "
					"and supports OpenGL 4.5.",
					"Afterglow", MB_TOPMOST | MB_OK | MB_ICONERROR);
		return (-1);
	}

	Win32InitRawInput(Platform->Window.Handle);

	Win32ToggleFullscreen(&Platform->Window);
	ShowWindow(Platform->Window.Handle, SW_SHOW);
	Platform->Window.IsRunning = true;

	Win32LoadTextures(&Platform->Renderer2D, &Platform->OpenGL, &platformMemory);
	Win32LoadFont(&Platform->Renderer2D, &Platform->OpenGL,
				  "Data/Fonts/Poppins/Poppins-Regular.ttf", "Poppins", 24);

	Input gameInput = {};

	LARGE_INTEGER lastPerformanceCounter = {};
	QueryPerformanceCounter(&lastPerformanceCounter);
	while(Platform->Window.IsRunning)
	{
		LARGE_INTEGER currentPerformanceCounter = {};
		QueryPerformanceCounter(&currentPerformanceCounter);

		real64 secondsElapsed =
			((real64)currentPerformanceCounter.QuadPart - (real64)lastPerformanceCounter.QuadPart) /
			(real64)Platform->PerformanceCounter.Frequency.QuadPart;
		if(secondsElapsed > 0.1)
		{
			secondsElapsed = 0.1;
		}

		gameInput.DeltaTime = (real32)secondsElapsed;

		Win32InputReset(&gameInput);

		Win32ProcessPendingMessages(&Platform->Window, &gameInput);
		gameInput.WindowClientArea.X = (real32)Platform->Window.ClientAreaWidth;
		gameInput.WindowClientArea.Y = (real32)Platform->Window.ClientAreaHeight;

		if(Platform->Window.ReleaseInput)
		{
			Win32InputRelease(&gameInput);
			Platform->Window.ReleaseInput = false;
		}
		else if(GetFocus() == Platform->Window.Handle)
		{
			Win32InputPollGamepad(&Platform->Input, &gameInput);
		}

		if(Win32CheckGameDLL(&Platform->Game))
		{
			Win32UnloadGame(&Platform->Game);
			Win32LoadGame(&Platform->Game);
		}

		Output output = {};
		Platform->Game.GameUpdate(&gameMemory, &gameInput, &output);

		if(GetFocus() != Platform->Window.Handle)
		{
			output = {};
		}

		Win32SetCursorLock(&Platform->Window, output.LockCursor);

		Win32InputSetRumble(&Platform->Input, output.RumbleLow, output.RumbleHigh);

		for(uint32 soundIndex = 0; soundIndex < output.SoundCount; ++soundIndex)
		{
			Win32PlaySound(&Platform->Audio, output.Sounds[soundIndex].ID,
						   output.Sounds[soundIndex].Volume);
		}

		Win32BeginFrame(&Platform->OpenGL);

		Win32BeginRenderer2D(&Platform->Renderer2D);
		Platform->Game.GameRender(&gameMemory, &Platform->Renderer2D.DrawCommandList);
		Win32EndRenderer2D(&Platform->Renderer2D, &Platform->OpenGL);

		Win32EndFrame(&Platform->Window);

		lastPerformanceCounter = currentPerformanceCounter;
	}

	return (0);
}