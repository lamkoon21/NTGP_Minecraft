#include "ui.h"


// 화면 해상도에 맞는 핫바 정수 픽셀 배율 계산
static int HotbarScale(int screenWidth, int screenHeight)
{
	int sx = screenWidth / 320;
	int sy = (screenHeight + 1) / 240;
	int scale = (sx < sy) ? sx : sy;
	return (scale < 1) ? 1 : scale;
}

void UI::Init()
{
	glGenVertexArrays(1, &VAO);
	glGenBuffers(1, &VBO);
}

void UI::Render(int screenWidth, int screenHeight, bool showCrosshair)
{
	if (screenWidth <= 0 || screenHeight <= 0) return;

	int midX = screenWidth / 2;
	int midY = screenHeight / 2;

	if (showCrosshair) {
		glScissor(midX - 1, midY - 13, 2, 26);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
		glScissor(midX - 13, midY - 1, 26, 2);
		glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
	}
	//glDisable(GL_SCISSOR_TEST);

	int u = HotbarScale(screenWidth, screenHeight);
	int barWidth = 182 * u;
	int barHeight = 22 * u;
	int barLeft = midX - barWidth / 2;
	glScissor(barLeft, 0, barWidth, barHeight);

	float left = 2.0f * static_cast<float>(barLeft) / screenWidth - 1.0f;
	float right = 2.0f * static_cast<float>(barLeft + barWidth) / screenWidth - 1.0f;
	float bottom = -1.0f;
	float top = 2.0f * static_cast<float>(barHeight) / screenHeight - 1.0f;

	float vertices[] = {
		right, top,    0.0f, 1.0f, 1.0f,
		left,  top,    0.0f, 0.0f, 1.0f,
		right, bottom, 0.0f, 1.0f, 0.0f,
		right, bottom, 0.0f, 1.0f, 0.0f,
		left,  top,    0.0f, 0.0f, 1.0f,
		left,  bottom, 0.0f, 0.0f, 0.0f
	};

	glBindVertexArray(VAO);
	glBindBuffer(GL_ARRAY_BUFFER, VBO);

	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
	glEnableVertexAttribArray(2);

	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glBufferData(GL_ARRAY_BUFFER, 30 * sizeof(float), vertices, GL_STATIC_DRAW);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	glDisable(GL_BLEND);
	glEnable(GL_DEPTH_TEST);
}

void UI::Render2(int screenWidth, int screenHeight, int n)
{
	if (screenWidth <= 0 || screenHeight <= 0) return;

	// 선택 슬롯 위치에 테두리 상단 24x22 영역 출력
	int u = HotbarScale(screenWidth, screenHeight);
	int midX = screenWidth / 2;
	int barLeft = midX - (182 * u) / 2;
	int selLeft = barLeft + (-1 + 20 * n) * u;
	int selWidth = 24 * u;
	int selBottom = u;
	int selHeight = 22 * u;

	glScissor(selLeft, selBottom, selWidth, selHeight);

	float left = 2.0f * static_cast<float>(selLeft) / screenWidth - 1.0f;
	float right = 2.0f * static_cast<float>(selLeft + selWidth) / screenWidth - 1.0f;
	float bottom = 2.0f * static_cast<float>(selBottom) / screenHeight - 1.0f;
	float top = 2.0f * static_cast<float>(selBottom + selHeight) / screenHeight - 1.0f;
	constexpr float vBottom = 2.0f / 24.0f;

	float vertices[] = {
		right, top,    -0.1f, 1.0f, 1.0f,
		left,  top,    -0.1f, 0.0f, 1.0f,
		right, bottom, -0.1f, 1.0f, vBottom,
		right, bottom, -0.1f, 1.0f, vBottom,
		left,  top,    -0.1f, 0.0f, 1.0f,
		left,  bottom, -0.1f, 0.0f, vBottom
	};
	
	
	glBindVertexArray(VAO);
	glBindBuffer(GL_ARRAY_BUFFER, VBO);

	glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)0);
	glEnableVertexAttribArray(0);
	glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 5 * sizeof(float), (void*)(3 * sizeof(float)));
	glEnableVertexAttribArray(2);

	glDisable(GL_DEPTH_TEST);
	glEnable(GL_BLEND);
	glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
	glBufferData(GL_ARRAY_BUFFER, 30 * sizeof(float), vertices, GL_STATIC_DRAW);
	glDrawArrays(GL_TRIANGLES, 0, 6);
	glDisable(GL_BLEND);
	glEnable(GL_DEPTH_TEST);
}