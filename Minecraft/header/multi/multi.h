#pragma once
#ifndef MULTI_H
#define MULTI_H

#include "GL/glew.h"
#include "GL/freeglut.h"
#include "glm/ext.hpp"
#include <algorithm>
#include <array>
#include <chrono>
#include <cmath>
#include <cstddef>
#include <map>
#include "../shader/shader.h"
#include "../stb_image/stb_image.h"
#include <cstdint>
#include <string>
#include <iostream>

float MUI_background[] = {
	// 위치               // 컬러             // 텍스처 좌표
	1.2f,  1.2f, 0.0f,   1.0f, 0.0f, 0.0f,   1.0f, 1.0f,   // 우측 상단
	1.2f, -2.4f, 0.0f,   0.0f, 1.0f, 0.0f,   1.0f, 0.0f,   // 우측 하단
   -1.2f, -2.4f, 0.0f,   0.0f, 0.0f, 1.0f,   0.0f, 0.0f,   // 좌측 하단
   -1.2f,  1.2f, 0.0f,   1.0f, 1.0f, 0.0f,   0.0f, 1.0f    // 좌측 상단
};

float MUI_IP_input_window[] = {
	// 위치                   // 컬러             // 텍스처 좌표
	0.4005f,  0.10f, 0.0f,  1.0f, 0.0f, 0.0f,   1.0f, 1.0f,   // 우측 상단
	0.4005f, -0.06f, 0.0f,  0.0f, 1.0f, 0.0f,   1.0f, 0.9f,   // 우측 하단
   -0.4995f, -0.06f, 0.0f,  0.0f, 0.0f, 1.0f,   0.0f, 0.9f,   // 좌측 하단
   -0.4995f,  0.10f, 0.0f,  1.0f, 1.0f, 0.0f,   0.0f, 1.0f    // 좌측 상단
};

float MUI_enter_ip_words[] = {
	// 위치                            // 컬러             // 텍스처 좌표
	 63.0f / 640.0f, 85.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   0.605f, 0.07f,   // 우측 상단
	 63.0f / 640.0f, 61.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   0.605f, 0.03f,   // 우측 하단
	-63.0f / 640.0f, 61.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.395f, 0.03f,   // 좌측 하단
	-63.0f / 640.0f, 85.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.395f, 0.07f    // 좌측 상단
};

float MUI_enter_button[] = {
	// 위치                   // 컬러             // 텍스처 좌표
	0.4995f,  0.10f, 0.0f,  1.0f, 0.0f, 0.0f,   0.1f, 0.5f,   // 우측 상단
	0.4995f, -0.06f, 0.0f,  0.0f, 1.0f, 0.0f,   0.1f, 0.4f,   // 우측 하단
	0.4095f, -0.06f, 0.0f,  0.0f, 0.0f, 1.0f,   0.0f, 0.4f,   // 좌측 하단
	0.4095f,  0.10f, 0.0f,  1.0f, 1.0f, 0.0f,   0.0f, 0.5f    // 좌측 상단
};

float MUI_enter_button_activate[] = {
	// 위치                   // 컬러             // 텍스처 좌표
	0.4995f,  0.10f, 0.0f,  1.0f, 0.0f, 0.0f,   0.1f, 0.4f,   // 우측 상단
	0.4995f, -0.06f, 0.0f,  0.0f, 1.0f, 0.0f,   0.1f, 0.3f,   // 우측 하단
	0.4095f, -0.06f, 0.0f,  0.0f, 0.0f, 1.0f,   0.0f, 0.3f,   // 좌측 하단
	0.4095f,  0.10f, 0.0f,  1.0f, 1.0f, 0.0f,   0.0f, 0.4f    // 좌측 상단
};

float MUI_quit_button[] = {
	// 위치                     // 컬러             // 텍스처 좌표
	0.21375f, -0.32f, 0.0f,   1.0f, 0.0f, 0.0f,   0.475f, 0.8f,   // 우측 상단
	0.21375f, -0.48f, 0.0f,   0.0f, 1.0f, 0.0f,   0.475f, 0.7f,   // 우측 하단
   -0.21375f, -0.48f, 0.0f,   0.0f, 0.0f, 1.0f,   0.000f, 0.7f,   // 좌측 하단
   -0.21375f, -0.32f, 0.0f,   1.0f, 1.0f, 0.0f,   0.000f, 0.8f    // 좌측 상단
};

float MUI_quit_button_activate[] = {
	// 위치                     // 컬러             // 텍스처 좌표
	0.21375f, -0.32f, 0.0f,   1.0f, 0.0f, 0.0f,   0.475f, 0.7f,   // 우측 상단
	0.21375f, -0.48f, 0.0f,   0.0f, 1.0f, 0.0f,   0.475f, 0.6f,   // 우측 하단
   -0.21375f, -0.48f, 0.0f,   0.0f, 0.0f, 1.0f,   0.000f, 0.6f,   // 좌측 하단
   -0.21375f, -0.32f, 0.0f,   1.0f, 1.0f, 0.0f,   0.000f, 0.7f    // 좌측 상단
};

float MUI_enter_arrow[] = {
	// 위치                    // 컬러             // 텍스처 좌표
	0.47925f,  0.064f, 0.0f,  1.0f, 0.0f, 0.0f,   0.525f, 0.280f,   // 우측 상단
	0.47925f, -0.024f, 0.0f,  0.0f, 1.0f, 0.0f,   0.525f, 0.225f,   // 우측 하단
	0.42975f, -0.024f, 0.0f,  0.0f, 0.0f, 1.0f,   0.470f, 0.225f,   // 좌측 하단
	0.42975f,  0.064f, 0.0f,  1.0f, 1.0f, 0.0f,   0.470f, 0.280f    // 좌측 상단
};

float MUI_quit_words[] = {
	// 위치                             // 컬러             // 텍스처 좌표
	 87.0f / 640.0f, -132.0f / 360.0f, 0.0f,  1.0f, 0.0f, 0.0f,   0.645f, 0.17f,   // 우측 상단
	 87.0f / 640.0f, -156.0f / 360.0f, 0.0f,  0.0f, 1.0f, 0.0f,   0.645f, 0.13f,   // 우측 하단
	-87.0f / 640.0f, -156.0f / 360.0f, 0.0f,  0.0f, 0.0f, 1.0f,   0.355f, 0.13f,   // 좌측 하단
	-87.0f / 640.0f, -132.0f / 360.0f, 0.0f,  1.0f, 1.0f, 0.0f,   0.355f, 0.17f    // 좌측 상단
};

// 접속 중, 로딩(0~5), 오류 사유(6~11), 오류 제목(12~13), 취소 버튼(14) 텍스처 사각형
const float MUI_status_words[][4 * 8] = {
	// 0: Connecting.
	{
		 150.0f / 640.0f, 74.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   0.5f, 1.0f,
		 150.0f / 640.0f, 14.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   0.5f, 0.9f,
		-150.0f / 640.0f, 14.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.0f, 0.9f,
		-150.0f / 640.0f, 74.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.0f, 1.0f
	},
	// 1: Connecting..
	{
		 150.0f / 640.0f, 74.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   0.5f, 0.9f,
		 150.0f / 640.0f, 14.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   0.5f, 0.8f,
		-150.0f / 640.0f, 14.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.0f, 0.8f,
		-150.0f / 640.0f, 74.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.0f, 0.9f
	},
	// 2: Connecting...
	{
		 150.0f / 640.0f, 74.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   0.5f, 0.8f,
		 150.0f / 640.0f, 14.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   0.5f, 0.7f,
		-150.0f / 640.0f, 14.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.0f, 0.7f,
		-150.0f / 640.0f, 74.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.0f, 0.8f
	},
	// 3: Loading.
	{
		 150.0f / 640.0f, 74.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   0.5f, 0.7f,
		 150.0f / 640.0f, 14.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   0.5f, 0.6f,
		-150.0f / 640.0f, 14.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.0f, 0.6f,
		-150.0f / 640.0f, 74.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.0f, 0.7f
	},
	// 4: Loading..
	{
		 150.0f / 640.0f, 74.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   0.5f, 0.6f,
		 150.0f / 640.0f, 14.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   0.5f, 0.5f,
		-150.0f / 640.0f, 14.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.0f, 0.5f,
		-150.0f / 640.0f, 74.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.0f, 0.6f
	},
	// 5: Loading...
	{
		 150.0f / 640.0f, 74.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   0.5f, 0.5f,
		 150.0f / 640.0f, 14.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   0.5f, 0.4f,
		-150.0f / 640.0f, 14.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.0f, 0.4f,
		-150.0f / 640.0f, 74.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.0f, 0.5f
	},
	// 6: Server is full
	{
		 150.0f / 640.0f,  17.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   1.0f, 1.0f,
		 150.0f / 640.0f, -43.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   1.0f, 0.9f,
		-150.0f / 640.0f, -43.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.5f, 0.9f,
		-150.0f / 640.0f,  17.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.5f, 1.0f
	},
	// 7: Version mismatch
	{
		 150.0f / 640.0f,  17.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   1.0f, 0.9f,
		 150.0f / 640.0f, -43.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   1.0f, 0.8f,
		-150.0f / 640.0f, -43.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.5f, 0.8f,
		-150.0f / 640.0f,  17.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.5f, 0.9f
	},
	// 8: No response
	{
		 150.0f / 640.0f,  17.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   1.0f, 0.8f,
		 150.0f / 640.0f, -43.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   1.0f, 0.7f,
		-150.0f / 640.0f, -43.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.5f, 0.7f,
		-150.0f / 640.0f,  17.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.5f, 0.8f
	},
	// 9: Connection failed
	{
		 150.0f / 640.0f,  17.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   1.0f, 0.7f,
		 150.0f / 640.0f, -43.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   1.0f, 0.6f,
		-150.0f / 640.0f, -43.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.5f, 0.6f,
		-150.0f / 640.0f,  17.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.5f, 0.7f
	},
	// 10: Canceled
	{
		 150.0f / 640.0f,  17.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   1.0f, 0.6f,
		 150.0f / 640.0f, -43.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   1.0f, 0.5f,
		-150.0f / 640.0f, -43.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.5f, 0.5f,
		-150.0f / 640.0f,  17.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.5f, 0.6f
	},
	// 11: Disconnected
	{
		 150.0f / 640.0f,  17.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   1.0f, 0.5f,
		 150.0f / 640.0f, -43.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   1.0f, 0.4f,
		-150.0f / 640.0f, -43.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.5f, 0.4f,
		-150.0f / 640.0f,  17.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.5f, 0.5f
	},
	// 12: Failed to connect to the server
	{
		 300.0f / 640.0f, 81.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   1.0f, 0.4f,
		 300.0f / 640.0f, 21.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   1.0f, 0.3f,
		-300.0f / 640.0f, 21.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.0f, 0.3f,
		-300.0f / 640.0f, 81.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.0f, 0.4f
	},
	// 13: Connection Lost
	{
		 300.0f / 640.0f, 81.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   1.0f, 0.3f,
		 300.0f / 640.0f, 21.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   1.0f, 0.2f,
		-300.0f / 640.0f, 21.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.0f, 0.2f,
		-300.0f / 640.0f, 81.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.0f, 0.3f
	},
	// 14: Cancel
	{
		 150.0f / 640.0f, -114.0f / 360.0f, 0.0f,   1.0f, 0.0f, 0.0f,   0.5f, 0.2f,
		 150.0f / 640.0f, -174.0f / 360.0f, 0.0f,   0.0f, 1.0f, 0.0f,   0.5f, 0.1f,
		-150.0f / 640.0f, -174.0f / 360.0f, 0.0f,   0.0f, 0.0f, 1.0f,   0.0f, 0.1f,
		-150.0f / 640.0f, -114.0f / 360.0f, 0.0f,   1.0f, 1.0f, 0.0f,   0.0f, 0.2f
	}
};

unsigned int MUI_indices[] = {
		0, 1, 3, // first triangle
		1, 2, 3  // second triangle
};

GLuint VAO_MUI_background;
GLuint VAO_MUI_ui[5];
GLuint VAO_MUI_words[4];

GLuint VBO_MUI_background;
GLuint VBO_MUI_ui[5];
GLuint VBO_MUI_words[4];

GLuint EBO_MUI_background;
GLuint EBO_MUI_ui[5];
GLuint EBO_MUI_words[4];

std::map<std::string, unsigned int> multi_textures = { };

class Multi
{
public:
	Shader multiShader;

	bool is_loading = false;
	bool is_error = false;
	bool is_connection_lost = false;

	// 초기 패킷 전체 개수와 실제 게임에 적용한 개수
	uint32_t initial_packet_count = 0;
	uint32_t applied_packet_count = 0;

	void Init()
	{
		multiShader.setShader("shader/vertex_title.glsl", "shader/fragment_title.glsl"); // title 셰이더 재활용

		//background
		glGenVertexArrays(1, &VAO_MUI_background);
		glGenBuffers(1, &VBO_MUI_background);
		glGenBuffers(1, &EBO_MUI_background);

		glBindVertexArray(VAO_MUI_background);

		glBindBuffer(GL_ARRAY_BUFFER, VBO_MUI_background);
		glBufferData(GL_ARRAY_BUFFER, sizeof(MUI_background), MUI_background, GL_STATIC_DRAW);

		glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO_MUI_background);
		glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(MUI_indices), MUI_indices, GL_STATIC_DRAW);


		// position attribute
		glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
		glEnableVertexAttribArray(0);
		// color attribute
		glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
		glEnableVertexAttribArray(1);
		// texture coord attribute
		glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
		glEnableVertexAttribArray(2);

		//ui
		for (int i = 0; i < 5; ++i)
		{
			//button
			glGenVertexArrays(1, &VAO_MUI_ui[i]);
			glGenBuffers(1, &VBO_MUI_ui[i]);
			glGenBuffers(1, &EBO_MUI_ui[i]);

			glBindVertexArray(VAO_MUI_ui[i]);

			glBindBuffer(GL_ARRAY_BUFFER, VBO_MUI_ui[i]);

			switch (i) // UI에 대한 버퍼 데이터 설정
			{
			case 0:
				glBufferData(GL_ARRAY_BUFFER, sizeof(MUI_enter_button), MUI_enter_button, GL_STATIC_DRAW);
				break;
			case 1:
				glBufferData(GL_ARRAY_BUFFER, sizeof(MUI_quit_button), MUI_quit_button, GL_STATIC_DRAW);
				break;
			case 2:
				glBufferData(GL_ARRAY_BUFFER, sizeof(MUI_IP_input_window), MUI_IP_input_window, GL_STATIC_DRAW);
				break;
			case 3:
				glBufferData(GL_ARRAY_BUFFER, sizeof(MUI_enter_button_activate), MUI_enter_button_activate, GL_STATIC_DRAW);
				break;
			case 4:
				glBufferData(GL_ARRAY_BUFFER, sizeof(MUI_quit_button_activate), MUI_quit_button_activate, GL_STATIC_DRAW);
				break;
			}

			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO_MUI_ui[i]);
			glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(MUI_indices), MUI_indices, GL_STATIC_DRAW);

			// position attribute
			glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
			glEnableVertexAttribArray(0);
			// color attribute
			glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
			glEnableVertexAttribArray(1);
			// texture coord attribute
			glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
			glEnableVertexAttribArray(2);

			if (i > 3) continue;

			//words
			glGenVertexArrays(1, &VAO_MUI_words[i]);
			glGenBuffers(1, &VBO_MUI_words[i]);
			glGenBuffers(1, &EBO_MUI_words[i]);

			glBindVertexArray(VAO_MUI_words[i]);

			glBindBuffer(GL_ARRAY_BUFFER, VBO_MUI_words[i]);

			switch (i)
			{
			case 0:
				glBufferData(GL_ARRAY_BUFFER, sizeof(MUI_enter_arrow), MUI_enter_arrow, GL_STATIC_DRAW);
				break;
			case 1:
				glBufferData(GL_ARRAY_BUFFER, sizeof(MUI_quit_words), MUI_quit_words, GL_STATIC_DRAW);
				break;
			case 2:
				glBufferData(GL_ARRAY_BUFFER, sizeof(MUI_enter_ip_words), MUI_enter_ip_words, GL_STATIC_DRAW);
				break;
			case 3:
				glBufferData(GL_ARRAY_BUFFER, sizeof(MUI_status_words), MUI_status_words, GL_STATIC_DRAW);
				break;
			}

			glBindBuffer(GL_ELEMENT_ARRAY_BUFFER, EBO_MUI_words[i]);
			glBufferData(GL_ELEMENT_ARRAY_BUFFER, sizeof(MUI_indices), MUI_indices, GL_STATIC_DRAW);

			// position attribute
			glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
			glEnableVertexAttribArray(0);
			// color attribute
			glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
			glEnableVertexAttribArray(1);
			// texture coord attribute
			glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
			glEnableVertexAttribArray(2);

		}

		// 입력 글자 & 커서 버퍼
		glGenVertexArrays(1, &IPtextVAO);
		glGenBuffers(1, &IPtextVBO);
		glBindVertexArray(IPtextVAO);
		glBindBuffer(GL_ARRAY_BUFFER, IPtextVBO);
		glVertexAttribPointer(0, 2, GL_FLOAT, GL_FALSE, sizeof(IpTextVertex), nullptr);
		glEnableVertexAttribArray(0);
		glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, sizeof(IpTextVertex),
			reinterpret_cast<const void*>(offsetof(IpTextVertex, u)));
		glEnableVertexAttribArray(2);
	}

	void render_multi(int width, int height)
	{
		if (width <= 0 || height <= 0)
			return;

		multiShader.use();

		// 배경: 기존 텍스처 유지
		UseTexture_multi("background");
		glBindVertexArray(VAO_MUI_background);
		glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);

		// 오류 화면: 제목, 사유, Quit to Title 버튼만 표시
		if (is_error)
		{
			RenderQuitButton();
			RenderStatusQuad(is_connection_lost ? 13 : 12);

			const int reasonSlot = ErrorReasonSlot(message);
			if (reasonSlot >= 0)
				RenderStatusQuad(reasonSlot);
			else
				RenderStatusText(width, height, message);
			return;
		}

		// 로딩 화면: 중앙 Loading... 애니메이션 표시
		if (is_loading)
		{
			RenderStatusQuad(3 + AnimationFrame());
			return;
		}

		// 접속 중 화면: 중앙 Connecting... 애니메이션과 Cancel 버튼 표시
		if (message == "Connecting...")
		{
			RenderCancelButton();
			RenderStatusQuad(AnimationFrame());
			return;
		}

		// 버튼·입력창·안내 문구: 기존 텍스처 유지
		UseTexture_multi("button");

		for (int i = 0; i < 3; ++i)
		{
			if (i == 0 && select_menu == 1)
				glBindVertexArray(VAO_MUI_ui[3]);
			else if (i == 1 && select_menu == -1)
				glBindVertexArray(VAO_MUI_ui[4]);
			else
				glBindVertexArray(VAO_MUI_ui[i]);

			glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);

			glBindVertexArray(VAO_MUI_words[i]);
			glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
		}

		// 입력한 IP: 기존 글자 텍스처 유지
		RenderIpText(width, height);

		if (!message.empty())
			RenderStatusText(width, height, message);
	}

	void UseTexture_multi(const char* key)
	{
		if (multi_textures.find(key) != multi_textures.end()) {
			glBindTexture(GL_TEXTURE_2D, multi_textures[key]);
		}
		else {
			std::cerr << "ERROR! Can't use undefined key\n";
		}
	}

	void EnterTexture_multi()
	{
		multi_textures.clear();
		// multi tex
		InsertTexture_multi("background", "resource/texture/title/background.png"); // title background 재활용
		// ui tex
		InsertTexture_multi("button", "resource/texture/ui/multiplay_ui.png");
		InsertTexture_multi("ip_font", "resource/texture/ui/ip_font.png");
		InsertTexture_multi("status", "resource/texture/ui/multiplay_status.png");
	}

	void SetTexture_multi(const char* filename, unsigned int& texture)
	{
		stbi_set_flip_vertically_on_load(true);
		glGenTextures(1, &texture);
		glBindTexture(GL_TEXTURE_2D, texture);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_CLAMP_TO_BORDER);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_CLAMP_TO_BORDER);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_NEAREST);
		glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_NEAREST);
		int width, height, nrChannels;
		unsigned char* data = stbi_load(filename, &width, &height, &nrChannels, 0);
		if (data) {
			glTexImage2D(GL_TEXTURE_2D, 0, GL_RGBA, width, height, 0, GL_RGBA, GL_UNSIGNED_BYTE, data);
			glGenerateMipmap(GL_TEXTURE_2D);
		}
		else {
			std::cerr << filename << " Failed to load texture\n" << std::endl;
		}
		stbi_image_free(data);
	}

	void InsertTexture_multi(const char* key, const char* filename)
	{
		if (multi_textures.find(key) != multi_textures.end()) {
			std::cerr << "ERROR! Duplicate texture key can\'t be used\n";
		}
		else {
			unsigned int texture;
			SetTexture_multi(filename, texture);
			multi_textures.insert({ key, texture });
		}
	}

	std::string ip;
	std::string message; // 화면에 표시할 메시지 (Connecting..., Connection failed, Disconnected)
	int select_menu = 0;
	bool is_open = false;

	// main에서 요청을 처리한 뒤 false로 되돌림
	bool request_connect = false;
	bool request_cancel = false;
	bool go_to_title = false;

	// 화면을 연다. 처음 들어올 때와 접속 실패 · 끊김으로 돌아올 때 모두 사용
	// 마지막으로 입력한 IP는 그대로 두고 표시할 메시지만 바꾼다.
	// 깊이 테스트 · 컬링 · 커서 같은 GL 상태는 바꾸지 않는다.
	// 게임 화면에서 돌아올 때는 부르는 쪽(IdleFunction의 끊김 처리)이 먼저 되돌린다.
	void Open(const std::string& msg)
	{
		is_open = true;
		is_error = false;
		is_connection_lost = false;
		message = msg;

		// 남아 있던 요청을 지워 같은 요청으로 다시 접속하거나 타이틀로 가지 않게 한다.
		request_connect = false;
		request_cancel = false;
		go_to_title = false;
		select_menu = 0;

		// 화면을 열자마자 입력 커서가 보이도록 깜빡임을 처음부터 시작한다.
		cursorBlinkStart = std::chrono::steady_clock::now();

		// 초기화
		is_loading = false;
		initial_packet_count = 0;
		applied_packet_count = 0;
	}

	// 입장 성공 후 로딩 화면으로 전환
	void OpenLoading(uint32_t initialPacketCount)
	{
		is_open = true;
		is_error = false;
		is_connection_lost = false;
		is_loading = true;
		message.clear();
		request_connect = false;
		request_cancel = false;
		go_to_title = false;
		select_menu = 0;
		initial_packet_count = initialPacketCount;
		applied_packet_count = 0;
		cursorBlinkStart = std::chrono::steady_clock::now();
	}

	// 접속 실패나 연결 끊김 시 사유와 Quit to Title 버튼만 있는 오류 화면 열기
	void OpenError(const std::string& reason, bool connectionLost = false)
	{
		is_open = true;
		is_error = true;
		is_connection_lost = connectionLost;
		is_loading = false;
		message = reason;
		request_connect = false;
		request_cancel = false;
		go_to_title = false;
		select_menu = 0;
		initial_packet_count = 0;
		applied_packet_count = 0;
	}

	int AnimationFrame() const
	{
		if (is_error)
			return 0;

		const auto elapsed = std::chrono::steady_clock::now() - cursorBlinkStart;
		if (message == "Connecting..." || is_loading)
			return static_cast<int>((elapsed / std::chrono::milliseconds(400)) % 3);
		return static_cast<int>((elapsed / std::chrono::milliseconds(500)) % 2);
	}

	void Input_keyboard(unsigned char key)
	{
		// 오류 화면에서는 ESC와 Enter로 타이틀 복귀
		if (is_error)
		{
			if (key == 27 || key == 13)
				go_to_title = true;
			return;
		}

		// 접속 또는 로딩 중 ESC 입력 시 취소 요청 전달
		if (key == 27)
		{
			request_connect = false;
			if (message == "Connecting..." || is_loading)
				request_cancel = true;
			else
				go_to_title = true;
			return;
		}

		// 접속 중 화면에서 Enter로 선택된 Cancel 실행
		if (message == "Connecting...")
		{
			if (key == 13 && select_menu == -1)
				request_cancel = true;
			return;
		}

		// 접속 요청 대기·접속 중·로딩 중에는
	// Enter와 IP 편집을 막는다.
		const bool busy =
			request_connect ||
			is_loading;

		if (busy || go_to_title)
			return;

		switch (key)
		{
		case 8: // BACKSPACE
			if (!ip.empty())
				ip.pop_back();
			break;

		case 13: // ENTER
			if (select_menu == -1)
				go_to_title = true;
			else if (!ip.empty())
				request_connect = true;
			break;

		default:
			// IPv4 주소: 숫자와 점만 입력, 최대 15글자
			if (ip.size() < maxIpLength && ((key >= '0' && key <= '9') || key == '.'))
				ip += key;
			break;
		}
	}

	// 방향키 입력: SpecialKeyboard()에서 호출
	void Input_specialkeyboard(int key)
	{
		if (is_loading)
			return;

		if (is_error || message == "Connecting...")
		{
			if (key == GLUT_KEY_UP || key == GLUT_KEY_DOWN)
				select_menu = -1;
			return;
		}

		switch (key)
		{
		case GLUT_KEY_UP:
			if (select_menu == 0)
				select_menu = 1;
			else
				select_menu *= -1;
			break;

		case GLUT_KEY_DOWN:
			if (select_menu == 0)
				select_menu = -1;
			else
				select_menu *= -1;
			break;
		}
	}

	void Input_mouse(int button, int state, float x, float y)
	{
		if (is_loading)
			return;

		if (button == GLUT_LEFT_BUTTON && state == GLUT_DOWN)
		{
			// 클릭한 위치에 맞춰 메뉴 선택 갱신
			Input_motion(x, y);

			// enter button
			if (select_menu == 1 && !ip.empty() && !request_connect &&
				!go_to_title && !is_error && message != "Connecting...")
				request_connect = true;

			// cancel or quit button
			else if (select_menu == -1)
			{
				if (message == "Connecting...")
					request_cancel = true;
				else
					go_to_title = true;
			}
		}
	}

	void Input_motion(float x, float y)
	{
		if (is_loading)
		{
			select_menu = 0;
			return;
		}

		// 오류 및 접속 중 화면에서는 하단 버튼만 판정
		if (is_error || message == "Connecting...")
		{
			if (-0.21375f < x && x < 0.21375f && -0.48f < y && y < -0.32f)
				select_menu = -1;
			else
				select_menu = 0;
			return;
		}

		// enter button
		if (0.4095f < x && x < 0.4995f && -0.06f < y && y < 0.10f) select_menu = 1;

		// quit button
		else if (-0.21375f < x && x < 0.21375f && -0.48f < y && y < -0.32f) select_menu = -1;

		else select_menu = 0;
	}

private:
	// Quit to Title 버튼과 글자 렌더링
	void RenderQuitButton()
	{
		UseTexture_multi("button");
		glBindVertexArray(select_menu == -1 ? VAO_MUI_ui[4] : VAO_MUI_ui[1]);
		glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
		glBindVertexArray(VAO_MUI_words[1]);
		glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
	}

	// Connecting 화면 하단 Cancel 버튼과 글자 렌더링
	void RenderCancelButton()
	{
		UseTexture_multi("button");
		glBindVertexArray(select_menu == -1 ? VAO_MUI_ui[4] : VAO_MUI_ui[1]);
		glDrawElements(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0);
		RenderStatusQuad(14);
	}

	// 상태 및 오류 텍스처 슬롯 하나를 화면에 렌더링
	void RenderStatusQuad(int slot)
	{
		UseTexture_multi("status");
		glBindVertexArray(VAO_MUI_words[3]);
		glDrawElementsBaseVertex(GL_TRIANGLES, 6, GL_UNSIGNED_INT, 0, slot * 4);
	}

	// 오류 사유 문자열에 대응하는 텍스처 슬롯 번호 반환
	static int ErrorReasonSlot(const std::string& reason)
	{
		if (reason == "Server is full") return 6;
		if (reason == "Version mismatch") return 7;
		if (reason == "No response") return 8;
		if (reason == "Connection failed") return 9;
		if (reason == "Canceled") return 10;
		if (reason == "Disconnected") return 11;
		return -1;
	}
	struct IpTextVertex
	{
		float x, y;
		float u, v;
	};

	static constexpr std::size_t maxIpLength = 15;
	std::chrono::steady_clock::time_point cursorBlinkStart;
	GLuint IPtextVAO = 0;
	GLuint IPtextVBO = 0;

	void RenderIpText(int width, int height)
	{
		// 0.5초마다 커서를 깜빡임
		const bool showCursor = message != "Connecting..." && AnimationFrame() == 0;
		if ((ip.empty() && !showCursor) || width <= 0 || height <= 0)
			return;

		const float atlasWidth = 200.0f;
		const float atlasHeight = 150.0f;
		const float cellSize = 50.0f;
		const float glyphHeight = 32.0f;
		const float atlasBlockSize = 4.0f;

		// Enter IP 높이에 맞추고, 글꼴 블록마다 같은 수의 화면 픽셀을 사용
		const float screenPixelWidth = 2.0f / width;
		const float screenPixelHeight = 2.0f / height;
		const float labelHeight = (MUI_enter_ip_words[1] - MUI_enter_ip_words[9]) / screenPixelHeight;
		const float blockSize = std::max(1.0f, std::round(labelHeight / (glyphHeight / atlasBlockSize)));
		const float pixelWidth = (blockSize / atlasBlockSize) * screenPixelWidth;
		const float pixelHeight = (blockSize / atlasBlockSize) * screenPixelHeight;
		const float centerY = (MUI_IP_input_window[1] + MUI_IP_input_window[9]) * 0.5f;
		const float textTop = centerY + glyphHeight * pixelHeight * 0.5f;
		const float top = std::round((textTop + 1.0f) / screenPixelHeight) * screenPixelHeight - 1.0f;
		float left = std::round((MUI_IP_input_window[16] + 0.02f + 1.0f) / screenPixelWidth) * screenPixelWidth - 1.0f;

		std::array<IpTextVertex, (maxIpLength + 1) * 6> vertices;
		int vertexCount = 0;
		const std::size_t textLength = std::min(ip.size(), maxIpLength);
		// 커서가 보이면 문자열 끝에 한 칸 더 그림

		const std::size_t glyphCount = textLength + static_cast<std::size_t>(showCursor);
		for (std::size_t i = 0; i < glyphCount; ++i)
		{
			const bool isCursor = i == textLength;
			const char character = isCursor ? '_' : ip[i];
			const bool isDot = character == '.';
			const int cell = isCursor ? 11 : (isDot ? 10 : character - '0');
			const float glyphWidth = isDot ? 8.0f : 24.0f;
			const float sourceHeight = isCursor ? glyphHeight + atlasBlockSize : glyphHeight;
			const float atlasX = (cell % 4) * cellSize + 15.0f;
			const float atlasY = (cell / 4) * cellSize + 9.0f;
			const float uLeft = atlasX / atlasWidth;
			const float uRight = (atlasX + glyphWidth) / atlasWidth;
			const float vTop = 1.0f - atlasY / atlasHeight;
			const float vBottom = 1.0f - (atlasY + sourceHeight) / atlasHeight;
			const float right = left + glyphWidth * pixelWidth;
			const float bottom = top - sourceHeight * pixelHeight;

			vertices[vertexCount++] = { right, top, uRight, vTop };
			vertices[vertexCount++] = { right, bottom, uRight, vBottom };
			vertices[vertexCount++] = { left, top, uLeft, vTop };
			vertices[vertexCount++] = { right, bottom, uRight, vBottom };
			vertices[vertexCount++] = { left, bottom, uLeft, vBottom };
			vertices[vertexCount++] = { left, top, uLeft, vTop };
			left = right;
		}

		UseTexture_multi("ip_font");
		glBindVertexArray(IPtextVAO);
		glBindBuffer(GL_ARRAY_BUFFER, IPtextVBO);
		glBufferData(GL_ARRAY_BUFFER, vertexCount * sizeof(IpTextVertex), vertices.data(), GL_STREAM_DRAW);
		glDrawArrays(GL_TRIANGLES, 0, vertexCount);
	}

	void RenderStatusText(int width, int height,
		const std::string& text)
	{
		if (width <= 0 || height <= 0 || text.empty())
			return;

		GLint previousProgram = 0;
		glGetIntegerv(GL_CURRENT_PROGRAM, &previousProgram);

		glUseProgram(0);

		glPushAttrib(GL_ENABLE_BIT | GL_CURRENT_BIT);

		glDisable(GL_DEPTH_TEST);
		glDisable(GL_TEXTURE_2D);
		glDisable(GL_LIGHTING);
		glDisable(GL_FOG);
		glDisable(GL_ALPHA_TEST);

		glColor4f(1.0f, 1.0f, 1.0f, 1.0f);

		const auto* bytes =
			reinterpret_cast<const unsigned char*>(text.c_str());

		const int textWidth =
			glutBitmapLength(GLUT_BITMAP_HELVETICA_18, bytes);

		// 입력창 아래, 뒤로 가기 버튼 위
		glWindowPos2i(
			(width - textWidth) / 2,
			static_cast<int>(height * 0.39f)
		);

		glutBitmapString(GLUT_BITMAP_HELVETICA_18, bytes);

		glPopAttrib();
		glUseProgram(static_cast<GLuint>(previousProgram));
	}
};


#endif
