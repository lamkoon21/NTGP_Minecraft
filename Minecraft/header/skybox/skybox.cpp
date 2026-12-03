#include "skybox.h"


Skybox::~Skybox()
{
	glDeleteBuffers(3, skyboxReader.VBO);
	glDeleteVertexArrays(1, &VAO);
}

void Skybox::Init()
{
	skyboxReader.initBuffer(VAO);
}

void Skybox::Render()
{
	glBindVertexArray(VAO);
	glDrawArrays(GL_TRIANGLES, 0, SkyboxObj);
}
