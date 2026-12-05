#include "../network/net_client.h"
#include "character.h"
#include "../transform/tranform.h"
#include "../world/world.h"
#include "../chunk/chunk.h"
#include <cmath>


float Character::GetCurrentHeight() const
{
    return IsCrouching() ? CROUCH_HEIGHT : CHARACTER_HEIGHT;
}

bool Character::CanStandUp() const
{
    if (world == nullptr)
        return true;

    constexpr float itv = 0.001f;
    const glm::vec3 lower = Position + glm::vec3(-box_interval, CROUCH_HEIGHT, -box_interval);
    const glm::vec3 upper = Position + glm::vec3(box_interval, CHARACTER_HEIGHT, box_interval);
    const glm::ivec3 first(glm::floor(lower + glm::vec3(itv)));
    const glm::ivec3 last(glm::floor(upper - glm::vec3(itv)));
    for (int x = first.x; x <= last.x; ++x)
        for (int y = first.y; y <= last.y; ++y)
            for (int z = first.z; z <= last.z; ++z)
                if (world->WorldPosIsSolid(glm::vec3(x + 0.5f, y + 0.5f, z + 0.5f)) == 2)
                    return false;
    return true;
}

void Character::UpdateMotion(float dx, float dz)
{
    const float horizDist = std::sqrt(dx * dx + dz * dz);
    if (!motion_initialized || horizDist > 1.0f) {
        limb_swing_amount = 0.0f;
        BodyYaw = HeadYaw;
        motion_initialized = true;
        return;
    }

    const float targetAmount = glm::min(horizDist * 12.0f, 1.0f);
    limb_swing_amount += (targetAmount - limb_swing_amount) * 0.16f;
    if (limb_swing_amount < 0.001f)
        limb_swing_amount = 0.0f;

    limb_swing += limb_swing_amount * 0.222f;
    if (limb_swing >= glm::two_pi<float>())
        limb_swing -= glm::two_pi<float>();

    float targetYaw = BodyYaw;
    if (hand_swing_ticks > 0)
        targetYaw = HeadYaw;
    else if (horizDist > 0.01f) {
        const float moveYaw = glm::degrees(std::atan2(-dz, dx));
        const float yawDiff = std::remainder(HeadYaw - moveYaw, 360.0f);
        if (std::abs(yawDiff) > 95.0f)
            targetYaw = moveYaw + 180.0f;
        else
            targetYaw = moveYaw;
    }

    BodyYaw += std::remainder(targetYaw - BodyYaw, 360.0f) * 0.11f;
    float headBodyDiff = std::remainder(HeadYaw - BodyYaw, 360.0f);
    if (headBodyDiff > 75.0f)
        headBodyDiff = 75.0f;
    else if (headBodyDiff < -75.0f)
        headBodyDiff = -75.0f;
    BodyYaw = HeadYaw - headBodyDiff;
    // 머리와의 각도 차이가 50도를 넘으면 몸통을 시선 쪽으로 되당김
    if (std::abs(headBodyDiff) > 50.0f)
        BodyYaw += headBodyDiff * 0.08f;
    BodyYaw = std::remainder(BodyYaw, 360.0f);
}

void Character::PosUpdate()
{
    const float bodyRad = glm::radians(BodyYaw);
    const float headRad = glm::radians(HeadYaw);
    const float ds = glm::sin(bodyRad);
    const float dc = glm::cos(bodyRad);
    const glm::vec3 forward(dc, 0.0f, -ds);
    const glm::vec3 right(ds, 0.0f, dc);

    const float crouch = IsCrouching() ? 1.0f : 0.0f;
    const float crouchAngle = glm::radians(CROUCH_BODY_DEG * crouch);
    const glm::vec3 torsoTop = Position + glm::vec3(0.0f, 1.35f - 0.18f * crouch, 0.0f);
    BodyPos = torsoTop
        - forward * (0.675f * glm::sin(crouchAngle))
        - glm::vec3(0.0f, 0.675f * glm::cos(crouchAngle), 0.0f);

    HeadPos = Position + glm::vec3(0.0f, 1.35f - 0.23625f * crouch, 0.0f);
    LeftArmPos = torsoTop - right * 0.33751f;
    RightArmPos = torsoTop + right * 0.33751f;

    const glm::vec3 hipPos = Position - forward * (0.225f * crouch) + glm::vec3(0.0f, 0.675f, 0.0f);
    LeftLegPos = hipPos - right * 0.11251f;
    RightLegPos = hipPos + right * 0.11251f;

    const float eyeHeight = 1.62f - 0.35f * crouch_amount;
    camera.Position = glm::vec3(
        Position.x + 0.22501f * glm::cos(headRad),
        Position.y + eyeHeight,
        Position.z - 0.22501f * glm::sin(headRad));
}

Character::Character() 
{ 
    Position = glm::vec3(0.0f);
    PosUpdate();
}

Character::Character(World* world)
{
    this->world = world;
    Position = world->GetStartPos();
    PosUpdate();
}

Character::Character(World* world, glm::vec3 position)
{
    this->world = world;
    Position = position;
    PosUpdate();
}

void Character::SetPosition(const glm::vec3& pos)
{
    Position = pos;
    PosUpdate();
}

void Character::Init()
{
    characterReader[0].initBuffer(VAO_head);
    characterReader[1].initBuffer(VAO_body);
    characterReader[2].initBuffer(VAO_left_arm);
    characterReader[3].initBuffer(VAO_right_arm);
    characterReader[4].initBuffer(VAO_left_leg);
    characterReader[5].initBuffer(VAO_right_leg);

    glGenVertexArrays(1, &VAO_block);
    glGenBuffers(1, &VBO);
}

Character::~Character()
{
    for (int i = 0; i < 6; ++i)
        glDeleteBuffers(3, characterReader[i].VBO);

    glDeleteBuffers(1, &VBO);
    glDeleteVertexArrays(1, &VAO_block);
    glDeleteVertexArrays(1, &VAO_head);
    glDeleteVertexArrays(1, &VAO_body);
    glDeleteVertexArrays(1, &VAO_left_arm);
    glDeleteVertexArrays(1, &VAO_right_arm);
    glDeleteVertexArrays(1, &VAO_left_leg);
    glDeleteVertexArrays(1, &VAO_right_leg);
}

void Character::RenderCollideBox(Shader* shader)
{
    SRT(glm::vec3(1.0f), glm::vec3(0.0f), glm::vec3(0.0f), shader);
    glLineWidth(3.0f);
    glBegin(GL_LINE_LOOP);
    glVertex3f(Position.x - box_interval, Position.y + 0.01f, Position.z - box_interval);
    glVertex3f(Position.x - box_interval, Position.y + 0.01f, Position.z + box_interval);
    glVertex3f(Position.x + box_interval, Position.y + 0.01f, Position.z + box_interval);
    glVertex3f(Position.x + box_interval, Position.y + 0.01f, Position.z - box_interval);
    glEnd();

    glBegin(GL_LINES);
    glVertex3f(Position.x, Position.y + 0.01f, Position.z);
    glVertex3f(Position.x + 0.5f, Position.y + 0.01f, Position.z);
    glEnd();

    int x = static_cast<int>(Position.x);
    int y = static_cast<int>(Position.y);
    int z = static_cast<int>(Position.z);
    glLineWidth(6.0f);
    glBegin(GL_LINE_LOOP);
    glVertex3f(x, y + 0.01f, z);
    glVertex3f(x + 1, y + 0.01f, z);
    glVertex3f(x + 1, y + 0.01f, z + 1);
    glVertex3f(x, y + 0.01f, z + 1);
    glEnd();
}

// 팔 휘두르기 모션 시작 및 동기화 번호 증가
void Character::StartHandSwing()
{
    hand_swing_ticks = HAND_SWING_TICKS;
    ++swing_seq;
}

float Character::GetSwingProgress() const
{
    return hand_swing_ticks > 0 ? 1.0f - float(hand_swing_ticks) / HAND_SWING_TICKS : 0.0f;
}

glm::mat4 Character::GetRightArmTransform() const
{
    const float t = GetSwingProgress();
    const float stroke = glm::sin(glm::pi<float>() * glm::sqrt(t));
    // Lead outward while lifting, cross inward on the return stroke.
    const float sweep = glm::sin(2.0f * glm::pi<float>() * glm::sqrt(t));
    const float sideways = sweep * (sweep >= 0.0f ? 30.0f : 20.0f);
    const float armDeg = std::sin(limb_swing) * limb_swing_amount * 57.0f;
    const float resting = (blocks[block_kind] == BlockType::AIR ? -armDeg : 18.0f - armDeg * 0.5f)
        - (IsCrouching() ? CROUCH_ARM_DEG : 0.0f);
    // Yaw remains independent of aim pitch; only the arm elevation follows aim.
    const float elevation = resting * (1.0f - stroke) + (90.0f + HeadPitch) * stroke;
    const float yaw = glm::radians(BodyYaw);
    const glm::vec3 right(glm::sin(yaw), 0.0f, glm::cos(yaw));
    glm::mat4 model = glm::translate(glm::mat4(1.0f), RightArmPos - right * 0.1125f);
    model = glm::rotate(model, yaw, glm::vec3(0, 1, 0));
    model = glm::rotate(model, glm::radians(-sideways), glm::vec3(0, 1, 0));
    model = glm::rotate(model, glm::radians(elevation), glm::vec3(0, 0, 1));
    return glm::translate(model, glm::vec3(0, 0, 0.1125f));
}

glm::mat4 Character::GetFirstPersonTransform(bool block) const
{
    const float t = GetSwingProgress();
    const float stroke = glm::sin(glm::pi<float>() * glm::sqrt(t));
    const float dip = glm::sin(glm::pi<float>() * t);
    const float bobPhase = walk_dist * glm::pi<float>();
    const float bobSin = glm::sin(bobPhase) * walk_bob;
    const float bobCos = glm::abs(glm::cos(bobPhase) * walk_bob);
    // Camera-local coordinates: looking around cannot move the view model.
    glm::vec3 pos = block ? glm::vec3(0.70f, -0.77f, -1.05f) : glm::vec3(0.52f, -0.40f, -0.85f);
    pos += glm::vec3(bobSin * 0.55f, -bobCos * 0.45f, 0.0f);
    pos += glm::vec3(-0.50f * stroke, -0.30f * dip, -0.12f * stroke);
    glm::mat4 model = glm::translate(glm::mat4(1.0f), pos);
    model = glm::rotate(model, glm::radians(bobSin * 10.0f), glm::vec3(0, 0, 1));
    model = glm::rotate(model, glm::radians(glm::abs(glm::cos(bobPhase - 0.2f) * walk_bob) * 12.0f), glm::vec3(1, 0, 0));
    // Camera-space attack only: turn the right hand inward from its resting pose.
    // The quick inward stroke and slower recovery follow the reference footage.
    // Positive roll brings the fingertips toward screen-left, not outward.
    model = glm::rotate(model, glm::radians(55.0f * stroke), glm::vec3(0, 1, 0));
    model = glm::rotate(model, glm::radians(35.0f * stroke), glm::vec3(0, 0, 1));
    model = glm::rotate(model, glm::radians(-35.0f * stroke), glm::vec3(1, 0, 0));
    if (block) {
        model = glm::rotate(model, glm::radians(-15.0f), glm::vec3(1, 0, 0));
        model = glm::rotate(model, glm::radians(-25.0f), glm::vec3(0, 1, 0));
        model = glm::scale(model, glm::vec3(0.6f));
        return glm::translate(model, glm::vec3(-0.5f));
    }
    model = glm::rotate(model, glm::radians(140.0f), glm::vec3(0, 0, 1));
    model = glm::rotate(model, glm::radians(50.0f), glm::vec3(1, 0, 0));
    model = glm::rotate(model, glm::radians(10.0f), glm::vec3(0, 1, 0));
    // Preserve the tuned screen-space hand despite the smaller world mesh.
    model = glm::scale(model, glm::vec3(0.75f / 0.9f));
    return glm::translate(model, glm::vec3(0, 0.648f, 0.135f));
}

void Character::RenderFirstPersonArm(Shader* shader)
{
    if (blocks[block_kind] != BlockType::AIR) return;
    shader->setMat4("model", GetFirstPersonTransform(false));
    glBindVertexArray(VAO_right_arm);
    glDrawArrays(GL_TRIANGLES, 0, RightArmObj);
}

void Character::Render(Shader* shader)
{
    SRT(glm::vec3(1.0f), glm::vec3(0.0f, glm::radians(HeadYaw), glm::radians(HeadPitch)), HeadPos, shader);
    glBindVertexArray(VAO_head);
    glDrawArrays(GL_TRIANGLES, 0, HeadObj);

    const float armDeg = std::sin(limb_swing) * limb_swing_amount * 57.0f;
    const float legDeg = std::sin(limb_swing) * limb_swing_amount * 80.0f;
    const float crouch = IsCrouching() ? 1.0f : 0.0f;
    SRT(glm::vec3(1.0f), glm::vec3(0.0f, glm::radians(BodyYaw), glm::radians(-CROUCH_BODY_DEG * crouch)), BodyPos, shader);
    glBindVertexArray(VAO_body);
    glDrawArrays(GL_TRIANGLES, 0, BodyObj);

    {
        SRT(glm::vec3(1.0f), glm::vec3(0.0f, glm::radians(BodyYaw), glm::radians(armDeg - CROUCH_ARM_DEG * crouch)), LeftArmPos, shader);
        glBindVertexArray(VAO_left_arm);
        glDrawArrays(GL_TRIANGLES, 0, LeftArmObj);

        shader->setMat4("model", GetRightArmTransform());
        glBindVertexArray(VAO_right_arm);
        glDrawArrays(GL_TRIANGLES, 0, RightArmObj);
    }
    SRT(glm::vec3(1.0f), glm::vec3(0.0f, glm::radians(BodyYaw), -glm::radians(legDeg)), LeftLegPos, shader);
    glBindVertexArray(VAO_left_leg);
    glDrawArrays(GL_TRIANGLES, 0, LeftLegObj);

    SRT(glm::vec3(1.0f), glm::vec3(0.0f, glm::radians(BodyYaw), glm::radians(legDeg)), RightLegPos, shader);
    glBindVertexArray(VAO_right_leg);
    glDrawArrays(GL_TRIANGLES, 0, RightLegObj);

    if (!god_mode)
        RenderUI(shader);
}

void Character::SetBlockVertices()
{
    block_vertices.clear();

    for (int f = 0; f < 6; f++) // Back -Z, Front +Z, Top Face +Y, Bottom -Y, Left -X, RIght +X
    {
        for (int i = 0; i < 6; i++) {
            block_vertices.push_back(voxelVertex[voxelTris[f][i]].x);
            block_vertices.push_back(voxelVertex[voxelTris[f][i]].y);
            block_vertices.push_back(voxelVertex[voxelTris[f][i]].z);

            block_vertices.push_back(faceChecks[f].x);
            block_vertices.push_back(faceChecks[f].y);
            block_vertices.push_back(faceChecks[f].z);

            block_vertices.push_back(GetTextureUV(TextureIndex[blocks[block_kind]][f]).first + voxelUvs[i][0]);
            block_vertices.push_back(GetTextureUV(TextureIndex[blocks[block_kind]][f]).second + voxelUvs[i][1]);
        }
    }
}

void Character::RenderBlock(Shader* shader, bool firstPerson)
{
    if (block_vertices.size() == 0 || blocks[block_kind] == BlockType::AIR)
        return;

    glBindVertexArray(VAO_block);
    glBindBuffer(GL_ARRAY_BUFFER, VBO);
    
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    glBufferData(GL_ARRAY_BUFFER, block_vertices.size() * sizeof(float), block_vertices.data(), GL_STATIC_DRAW);

    glm::mat4 model;
    if (firstPerson) {
        model = GetFirstPersonTransform(true);
    }
    else {
        // Constant grip in arm space, attached to the end of the hand.
        glm::mat4 grip = glm::rotate(glm::mat4(1), glm::radians(-18.0f), glm::vec3(0, 0, 1));
        grip = glm::rotate(grip, glm::radians(30.0f), glm::vec3(0, 1, 0));
        model = glm::translate(GetRightArmTransform(), glm::vec3(0.18f, -0.657f, 0)) * grip;
        model = glm::scale(model, glm::vec3(0.36f));
        model = glm::translate(model, glm::vec3(-0.5f));
    }
    shader->setMat4("model", model);
    glDrawArrays(GL_TRIANGLES, 0, 36);

    //glDeleteVertexArrays(1, &VBO);
    //glDeleteVertexArrays(1, &VAO_block);
}

void Character::RenderUI(Shader* shader)
{
    SRT(glm::vec3(1.0f), glm::vec3(0.0f), glm::vec3(0.0f), shader);

    if (selectblock) {
        float itv = 0.001f;
        int x, y, z; 
        (selectBlockPos.x >= 0) ? x = static_cast<int>(selectBlockPos.x) : x = static_cast<int>(selectBlockPos.x + 0.0001f) - 1;
        y = static_cast<int>(selectBlockPos.y);
        (selectBlockPos.z >= 0) ? z = static_cast<int>(selectBlockPos.z) : z = static_cast<int>(selectBlockPos.z + 0.0001f) - 1;

        glLineWidth(2.0f);
        glBegin(GL_LINE_LOOP);
        glVertex3f(x - itv, y - itv, z - itv);
        glVertex3f(x + 1.0f + itv, y - itv, z - itv);
        glVertex3f(x + 1.0f + itv, y - itv, z + 1.0f + itv);
        glVertex3f(x - itv, y - itv, z + 1.0f + itv);
        glEnd();

        glBegin(GL_LINE_LOOP);
        glVertex3f(x - itv, y + 1.0f + itv, z - itv);
        glVertex3f(x + 1.0f + itv, y + 1.0f + itv, z - itv);
        glVertex3f(x + 1.0f + itv, y + 1.0f + itv, z + 1.0f + itv);
        glVertex3f(x - itv, y + 1.0f + itv, z + 1.0f + itv);
        glEnd();

        glBegin(GL_LINES);
        glVertex3f(x - itv, y - itv, z - itv);
        glVertex3f(x - itv, y + 1.0f + itv, z - itv);
        glVertex3f(x + 1.0f + itv, y - itv, z - itv);
        glVertex3f(x + 1.0f + itv, y + 1.0f + itv, z - itv);
        glVertex3f(x + 1.0f + itv, y - itv, z + 1.0f + itv);
        glVertex3f(x + 1.0f + itv, y + 1.0f + itv, z + 1.0f + itv);
        glVertex3f(x - itv, y - itv, z + 1.0f + itv);
        glVertex3f(x - itv, y + 1.0f + itv, z + 1.0f + itv);
        glEnd();
    }
    
}

void Character::Input()
{
    if (!god_mode) {
        if (GetAsyncKeyState(VK_SHIFT) & 0x8000) // shift
            move_state = 2;
        else if (move_state == 2 && !CanStandUp())
            move_state = 2;
        else if (GetAsyncKeyState(VK_CONTROL) & 0x8000) // ctrl
            move_state = 1;
        else
            move_state = 0;

        if ((GetAsyncKeyState(VK_SPACE) & 0x8000) && jump && jump_cooldown == 0) { // space
            speedY = 0.160f;
            jump = false;
        }
    }
    else {
        if (GetAsyncKeyState(VK_SHIFT) & 0x8000) // shift
            Position.y -= 0.3f;

        if (GetAsyncKeyState(VK_SPACE) & 0x8000) // space
            Position.y += 0.3f;
    }

    dir_front = 0;
    dir_left = 0;
    if (GetAsyncKeyState(0x57) & 0x8000) // up
        dir_front += 1;
    if (GetAsyncKeyState(0x53) & 0x8000) // down
        dir_front -= 1;
    if (GetAsyncKeyState(0x41) & 0x8000) // left
        dir_left += 1;
    if (GetAsyncKeyState(0x44) & 0x8000) // right
        dir_left -= 1;
    
    /*
    if (GetAsyncKeyState(VK_CONTROL) & 0x8000) // space
        Position.y -= 0.1f;
    */
}

void Character::ClearInput()
{
    dir_front = 0;
    dir_left = 0;
    speedX = 0.0f;
    speedZ = 0.0f;
    if (CanStandUp())
        move_state = 0;
    MouseInput(false, false);
}

void Character::KeyboardInput(unsigned char key)
{
    if (key >= '1' && key <= '9') {
        if (block_kind != key - '1' && key - '1' != 0) {
            block_kind = key - '1';
            SetBlockVertices();
        }
        else
            block_kind = key - '1';
    }
}

void Character::SpecialKeyboardInput(unsigned char key)
{
    if (key == GLUT_KEY_F5) {
        camera_mode = (camera_mode + 1) % 3;
    }

    if (key == GLUT_KEY_F1) {
        god_mode = !god_mode;
        if (god_mode)
            move_state = 0;
    }
}

void Character::MouseInput(bool left_state, bool right_state)
{
    // 좌클릭 쿨다운이 끝난 상태에서만 클릭 즉시 스윙 시작
    if (left_state && !mouse_left_state && del_block_time <= 0.0f)
        StartHandSwing();

    mouse_left_state = left_state;
    mouse_right_state = right_state;

    // 연타 시 서버 초당 제한에 걸리지 않도록 최소 대기 시간 유지
    constexpr float minClickDelay = 7.0f;
    if (!mouse_right_state)
        add_block_time = glm::min(add_block_time, minClickDelay);
    if (!mouse_left_state)
        del_block_time = glm::min(del_block_time, minClickDelay);
}

void Character::MouseWheelInput(int dir)
{
    if (dir > 0)
    {
        if (block_kind > 0) {
            block_kind -= 1;
            SetBlockVertices();
        }
        else {
            block_kind = 8;
            SetBlockVertices();
        }
    }
    else
    {
        if (block_kind < 8) {
            block_kind += 1;
            SetBlockVertices();
        }
        else
            block_kind = 0;
    }
}

void Character::Update()
{
    if (hand_swing_ticks > 0)
        --hand_swing_ticks;
    // Holding left click repeats complete swings regardless of raycast results.
    if (mouse_left_state && hand_swing_ticks == 0)
        StartHandSwing();

    // set angle
    HeadPitch = camera.Pitch;
    HeadYaw = -camera.Yaw;

    // set Pos
    float speed = 0.0f;
    if (dir_front != 0 && dir_left != 0)
        speed = CHARACTER_SPEED[move_state] / 1.4f;
    else if ((dir_front == 0) ^ (dir_left == 0))
        speed = CHARACTER_SPEED[move_state];

    if (god_mode)
        speed *= 5.0f;

    const float targetSpeedX = (static_cast<float>(dir_front) * glm::cos(glm::radians(HeadYaw)) + static_cast<float>(dir_left) * -glm::sin(glm::radians(HeadYaw))) * speed;
    const float targetSpeedZ = (static_cast<float>(dir_front) * -glm::sin(glm::radians(HeadYaw)) + static_cast<float>(dir_left) * -glm::cos(glm::radians(HeadYaw))) * speed;
    const glm::vec3 prevPos = Position;
    if (god_mode) {
        speedX = targetSpeedX;
        speedZ = targetSpeedZ;
        Position.x += speedX;
        Position.z += speedZ;
    }
    else {
        const float accel = jump ? 0.22f : 0.08f;
        speedX += (targetSpeedX - speedX) * accel;
        speedZ += (targetSpeedZ - speedZ) * accel;
        if (glm::abs(speedX) < 0.0005f) speedX = 0.0f;
        if (glm::abs(speedZ) < 0.0005f) speedZ = 0.0f;
    }

    add_block_time -= 1.0f;
    del_block_time -= 1.0f;
    if (jump_cooldown > 0)
        --jump_cooldown;

    if (!god_mode)
        PhysicsUpdate();
    else
        speedY = 0.0f;

    constexpr float BOB_DIST_SCALE[3] = { 0.55f, 0.55f, 0.40f }; // 걷기, 달리기, 웅크리기
    float targetBob = 0.0f;
    if (!god_mode && jump) {
        const float dx = Position.x - prevPos.x;
        const float dz = Position.z - prevPos.z;
        const float horizDist = glm::sqrt(dx * dx + dz * dz);
        walk_dist += horizDist * BOB_DIST_SCALE[move_state];
        if (walk_dist >= 2.0f)
            walk_dist -= 2.0f;
        targetBob = glm::min(horizDist * 1.4f, 0.12f);
    }
    walk_bob += (targetBob - walk_bob) * 0.15f;
    if (walk_bob < 0.0001f)
        walk_bob = 0.0f;

    // 일정 높이 아래로 떨어지면 기본 스폰 위치로 리스폰
    constexpr float RESPAWN_MIN_Y = -100.0f;
    if (Position.y < RESPAWN_MIN_Y) {
        Position = world->GetStartPos();
        speedX = 0.0f;
        speedY = 0.0f;
        speedZ = 0.0f;
        jump = false;
        jump_cooldown = 0;
        walk_bob = 0.0f;
    }

    UpdateMotion(Position.x - prevPos.x, Position.z - prevPos.z);

    const float targetCrouch = IsCrouching() ? 1.0f : 0.0f;
    crouch_amount += (targetCrouch - crouch_amount) * 0.25f;
    if (crouch_amount < 0.001f)
        crouch_amount = 0.0f;
    else if (crouch_amount > 0.999f)
        crouch_amount = 1.0f;

    const bool sprinting = !god_mode && move_state == 1 && (speedX * speedX + speedZ * speedZ > 0.0004f);
    const float targetSprintFov = sprinting ? 1.0f : 0.0f;
    sprint_fov += (targetSprintFov - sprint_fov) * 0.15f;
    if (sprint_fov < 0.001f)
        sprint_fov = 0.0f;
    else if (sprint_fov > 0.999f)
        sprint_fov = 1.0f;

    PosUpdate();
    BlockUpdate();
}

void Character::PhysicsUpdate()
{
    speedY = (speedY - GRAVITY_ACC * 0.001f) * 0.993f;
    if (speedY < -MAX_SPEED)
        speedY = -MAX_SPEED;

    const bool wasOnGround = jump;
    jump = false;
    const float height = GetCurrentHeight();
    const float itv = 0.001f;

    auto overlapsSolid = [&](const glm::vec3& pos) {
        const glm::vec3 lower = pos - glm::vec3(box_interval, 0.0f, box_interval);
        const glm::vec3 upper = pos + glm::vec3(box_interval, height, box_interval);
        const glm::ivec3 first(glm::floor(lower + glm::vec3(itv)));
        const glm::ivec3 last(glm::floor(upper - glm::vec3(itv)));
        for (int x = first.x; x <= last.x; ++x)
            for (int y = first.y; y <= last.y; ++y)
                for (int z = first.z; z <= last.z; ++z)
                    if (world->WorldPosIsSolid(glm::vec3(x + 0.5f, y + 0.5f, z + 0.5f)) == 2)
                        return true;
        return false;
    };

    // 블록과 겹친 경우 가까운 빈 경계로 보정하고 막혀 있으면 1칸 위 수평 공간 확인
    {
        const glm::vec3 lower = Position - glm::vec3(box_interval, 0.0f, box_interval);
        const glm::vec3 upper = Position + glm::vec3(box_interval, height, box_interval);
        const glm::ivec3 first(glm::floor(lower + glm::vec3(itv)));
        const glm::ivec3 last(glm::floor(upper - glm::vec3(itv)));
        bool overlapping = false;
        int minX = last.x, maxX = first.x;
        int minY = last.y, maxY = first.y;
        int minZ = last.z, maxZ = first.z;
        for (int x = first.x; x <= last.x; ++x)
            for (int y = first.y; y <= last.y; ++y)
                for (int z = first.z; z <= last.z; ++z) {
                    if (world->WorldPosIsSolid(glm::vec3(x + 0.5f, y + 0.5f, z + 0.5f)) != 2)
                        continue;
                    overlapping = true;
                    minX = glm::min(minX, x);
                    maxX = glm::max(maxX, x);
                    minY = glm::min(minY, y);
                    maxY = glm::max(maxY, y);
                    minZ = glm::min(minZ, z);
                    maxZ = glm::max(maxZ, z);
                }

        if (overlapping) {
            bool escaped = false;
            float bestDistSq = 1e30f;
            glm::vec3 bestPos = Position;
            auto tryCandidate = [&](const glm::vec3& candidate) {
                if (candidate.y < 0.0f || overlapsSolid(candidate))
                    return;
                const glm::vec3 delta = candidate - Position;
                const float distSq = glm::dot(delta, delta);
                if (distSq < bestDistSq) {
                    bestDistSq = distSq;
                    bestPos = candidate;
                    escaped = true;
                }
            };

            const glm::vec3 candidates[6] = {
                { minX - box_interval, Position.y, Position.z },
                { maxX + 1.0f + box_interval, Position.y, Position.z },
                { Position.x, Position.y, minZ - box_interval },
                { Position.x, Position.y, maxZ + 1.0f + box_interval },
                { Position.x, maxY + 1.0f, Position.z },
                { Position.x, minY - height, Position.z }
            };
            for (const glm::vec3& candidate : candidates)
                tryCandidate(candidate);

            if (!escaped) {
                const float stepY = glm::floor(Position.y) + 1.0f;
                const glm::vec3 stepCandidates[4] = {
                    { minX - box_interval, stepY, Position.z },
                    { maxX + 1.0f + box_interval, stepY, Position.z },
                    { Position.x, stepY, minZ - box_interval },
                    { Position.x, stepY, maxZ + 1.0f + box_interval }
                };
                for (const glm::vec3& candidate : stepCandidates)
                    tryCandidate(candidate);
            }

            if (escaped) {
                Position = bestPos;
                speedX = 0.0f;
                speedY = 0.0f;
                speedZ = 0.0f;
            }
        }
    }

    constexpr float sneakSupportRadius = 0.18f;
    auto hasFloorSupport = [&](const glm::vec3& pos) {
        const int y = static_cast<int>(glm::floor(pos.y - 0.05f));
        const int minX = static_cast<int>(glm::floor(pos.x - sneakSupportRadius + itv));
        const int maxX = static_cast<int>(glm::floor(pos.x + sneakSupportRadius - itv));
        const int minZ = static_cast<int>(glm::floor(pos.z - sneakSupportRadius + itv));
        const int maxZ = static_cast<int>(glm::floor(pos.z + sneakSupportRadius - itv));
        for (int x = minX; x <= maxX; ++x)
            for (int z = minZ; z <= maxZ; ++z)
                if (world->WorldPosIsSolid(glm::vec3(x + 0.5f, y + 0.5f, z + 0.5f)) == 2)
                    return true;
        return false;
    };

    const bool preventFall = (move_state == 2) && wasOnGround && hasFloorSupport(Position);

    // Resolve one axis at a time, so a wall cannot be mistaken for the floor.
    auto moveAxis = [&](int axis, float distance) {
        const float maxStep = (axis != 1 && preventFall) ? 0.01f : 0.25f;
        const int steps = static_cast<int>(glm::ceil(glm::abs(distance) / maxStep));
        if (steps == 0) return;
        const float step = distance / steps;
        for (int i = 0; i < steps; ++i) {
            const float prevAxisPos = Position[axis];
            Position[axis] += step;
            glm::vec3 lower = Position - glm::vec3(box_interval, 0.0f, box_interval);
            glm::vec3 upper = Position + glm::vec3(box_interval, height, box_interval);
            glm::ivec3 first(glm::floor(lower + glm::vec3(itv)));
            glm::ivec3 last(glm::floor(upper - glm::vec3(itv)));
            bool collided = false;
            float corrected = Position[axis];
            for (int x = first.x; x <= last.x; ++x)
                for (int y = first.y; y <= last.y; ++y)
                    for (int z = first.z; z <= last.z; ++z) {
                        // Query the cell center to avoid ambiguous negative boundaries.
                        if (world->WorldPosIsSolid(glm::vec3(x + 0.5f, y + 0.5f, z + 0.5f)) != 2)
                            continue;
                        const int cell = (axis == 0) ? x : ((axis == 1) ? y : z);
                        const float minExtent = (axis == 1) ? 0.0f : box_interval;
                        const float maxExtent = (axis == 1) ? height : box_interval;
                        if (step > 0.0f) {
                            if (prevAxisPos + maxExtent > cell + itv)
                                continue;
                            corrected = glm::min(corrected, cell - maxExtent);
                        }
                        else {
                            if (prevAxisPos - minExtent < cell + 1.0f - itv)
                                continue;
                            corrected = glm::max(corrected, cell + 1.0f + minExtent);
                        }
                        collided = true;
                    }
            if (collided) {
                Position[axis] = corrected;
                if (axis == 0) speedX = 0.0f;
                else if (axis == 2) speedZ = 0.0f;
                else if (axis == 1) {
                    if (step < 0.0f && !wasOnGround)
                        jump_cooldown = 4;
                    jump = step < 0.0f;
                    speedY = 0.0f;
                }
                break;
            }
            if (axis != 1 && preventFall && !hasFloorSupport(Position)) {
                Position[axis] = prevAxisPos;
                if (axis == 0) speedX = 0.0f;
                else if (axis == 2) speedZ = 0.0f;
                break;
            }
        }
    };

    moveAxis(0, speedX);
    moveAxis(2, speedZ);
    moveAxis(1, speedY);
}

void Character::BlockUpdate()
{
    selectblock = false;
    glm::vec3 headPos = camera.Position;
    glm::vec3 headDir = glm::normalize(camera.Front);

    constexpr float maxDist = 5.0f;
    constexpr float farDist = 1e30f;
    glm::ivec3 cell(glm::floor(headPos));
    glm::ivec3 step(0);
    glm::vec3 tMax(farDist);
    glm::vec3 tDelta(farDist);

    for (int axis = 0; axis < 3; ++axis) {
        if (headDir[axis] > 0.0f) {
            step[axis] = 1;
            tDelta[axis] = 1.0f / headDir[axis];
            tMax[axis] = (static_cast<float>(cell[axis] + 1) - headPos[axis]) * tDelta[axis];
        }
        else if (headDir[axis] < 0.0f) {
            step[axis] = -1;
            tDelta[axis] = -1.0f / headDir[axis];
            tMax[axis] = (headPos[axis] - static_cast<float>(cell[axis])) * tDelta[axis];
        }
    }

    // 광선이 가장 먼저 만나는 격자 면으로 한 칸씩 전진해 블록과 진입 방향 탐색
    while (true) {
        const glm::ivec3 prevCell = cell;
        float dist = 0.0f;

        if (tMax.x <= tMax.y && tMax.x <= tMax.z) {
            dist = tMax.x;
            tMax.x += tDelta.x;
            cell.x += step.x;
        }
        else if (tMax.y <= tMax.z) {
            dist = tMax.y;
            tMax.y += tDelta.y;
            cell.y += step.y;
        }
        else {
            dist = tMax.z;
            tMax.z += tDelta.z;
            cell.z += step.z;
        }

        if (dist > maxDist)
            break;

        const glm::vec3 cellCenter = glm::vec3(cell) + glm::vec3(0.5f);
        if (world->WorldPosIsSolid(cellCenter) == 2) {
            selectblock = true;
            selectBlockPos = cellCenter;
            nextBlockPos = glm::vec3(prevCell) + glm::vec3(0.5f);
            break;
        }
    }

    if (mouse_left_state && selectblock && del_block_time <= 0.0f) {
        std::pair<int, int> chunkPos = world->GetChunkPosFromWorldPos(selectBlockPos);
        // find chunk
        if (world->chunks.find({ chunkPos.first, chunkPos.second }) != world->chunks.end()) {

            std::pair<int, int> blockPos = world->GetBlockPosFromWorldPos(selectBlockPos);
            int by = static_cast<int>(selectBlockPos.y);
            const int worldX = chunkPos.first * ChunkWidth + blockPos.first;
            const int worldZ = chunkPos.second * ChunkWidth + blockPos.second;

            // 스윙 번호를 먼저 갱신해 이동 패킷과 함께 전송
            StartHandSwing();
            // 서버 거리 검사에 사용할 최신 이동 정보 먼저 등록
            QueueMove(this);
            // 멀티는 선반영 및 요청 등록, 싱글은 즉시 파괴
            if (!QueueBlockChange(world, worldX, by, worldZ, static_cast<uint8_t>(BlockType::AIR)))
                world->SetBlock(worldX, by, worldZ, BlockType::AIR);
            del_block_time = 15.0f;
        }
    }

    if (mouse_right_state && selectblock && add_block_time <= 0.0f) {
        if (blocks[block_kind] != BlockType::AIR) {
            const glm::vec3 blockMin = glm::floor(nextBlockPos);
            const glm::vec3 blockMax = blockMin + glm::vec3(1.0f);
            const glm::vec3 playerMin = Position - glm::vec3(box_interval, 0.0f, box_interval);
            const glm::vec3 playerMax = Position + glm::vec3(box_interval, GetCurrentHeight(), box_interval);
            // Use the same standing bounds as PhysicsUpdate. Touching a face
            // is allowed; any volume overlap (including feet/head) is not.
            const bool overlapsPlayer =
                blockMin.x < playerMax.x && blockMax.x > playerMin.x &&
                blockMin.y < playerMax.y && blockMax.y > playerMin.y &&
                blockMin.z < playerMax.z && blockMax.z > playerMin.z;
            if (overlapsPlayer || blockMin.y < 0.0f || blockMin.y >= ChunkHeight)
                return;
            // 설치 위치가 원격 플레이어 충돌 박스와 겹치는지 검사
            for (const Character* remote : Remotes()) {
                if (remote == nullptr || remote == this)
                    continue;
                const glm::vec3 remoteMin = remote->Position - glm::vec3(remote->box_interval, 0.0f, remote->box_interval);
                const glm::vec3 remoteMax = remote->Position + glm::vec3(remote->box_interval, remote->GetCurrentHeight(), remote->box_interval);
                if (blockMin.x < remoteMax.x && blockMax.x > remoteMin.x &&
                    blockMin.y < remoteMax.y && blockMax.y > remoteMin.y &&
                    blockMin.z < remoteMax.z && blockMax.z > remoteMin.z)
                    return;
            }
            const glm::vec3 blockCenter = blockMin + glm::vec3(0.5f);
            std::pair<int, int> chunkPos = world->GetChunkPosFromWorldPos(blockCenter);
            // find chunk
            if (world->chunks.find({ chunkPos.first, chunkPos.second }) != world->chunks.end()) {
                Chunk* chunk = world->chunks.find({ chunkPos.first, chunkPos.second })->second;
                std::pair<int, int> blockPos = world->GetBlockPosFromWorldPos(blockCenter);
                const int by = static_cast<int>(blockMin.y);
                if (chunk->blocks[blockPos.first][by][blockPos.second] != BlockType::AIR)
                    return;
                const int worldX = chunkPos.first * ChunkWidth + blockPos.first;
                const int worldZ = chunkPos.second * ChunkWidth + blockPos.second;
                const BlockType type = blocks[block_kind];

                // 스윙 번호를 먼저 갱신해 이동 패킷과 함께 전송
                StartHandSwing();
                // 서버 거리 검사에 사용할 최신 이동 정보 먼저 등록
                QueueMove(this);
                // 멀티는 선반영 및 요청 등록, 싱글은 즉시 설치
                if (!QueueBlockChange(world, worldX, by, worldZ, static_cast<uint8_t>(type)))
                    world->SetBlock(worldX, by, worldZ, type);

                add_block_time = 15.0f;
            }
        }
    }
}

glm::mat4 Character::GetViewMatrix()
{
    glm::vec3 cameraPos;
    glm::vec3 cameraFront;
    if (camera_mode == 0) {
        cameraPos = camera.Position;
        cameraFront = camera.Front;
    }
    if (camera_mode == 1) {
        cameraPos = camera.Position - 5.0f * glm::normalize(camera.Front);
        cameraFront = camera.Front;
    }
    if (camera_mode == 2) {
        cameraPos = camera.Position + 5.0f * glm::normalize(camera.Front);
        cameraFront = -camera.Front;
    }

    if (camera_mode != 0) {
        // Sweep a small camera box from the eyes to the desired position.
        // Stop at the first obstruction so even a thin wall cannot be crossed.
        const glm::vec3 direction = glm::normalize(cameraPos - camera.Position);
        constexpr float radius = 0.10f;
        constexpr float step = 0.05f;
        float safeDistance = 0.0f;
        for (int i = 1; i <= 100; ++i) {
            const float distance = i * step;
            const glm::vec3 probe = camera.Position + direction * distance;
            const glm::ivec3 first(glm::floor(probe - glm::vec3(radius)));
            const glm::ivec3 last(glm::floor(probe + glm::vec3(radius)));
            bool blocked = false;
            for (int x = first.x; x <= last.x && !blocked; ++x)
                for (int y = first.y; y <= last.y && !blocked; ++y)
                    for (int z = first.z; z <= last.z && !blocked; ++z)
                        blocked = world->WorldPosIsSolid(
                            glm::vec3(x + 0.5f, y + 0.5f, z + 0.5f)) == 2;
            if (blocked) break;
            safeDistance = distance;
        }
        cameraPos = camera.Position + direction * safeDistance;
    }

    return glm::lookAt(cameraPos, cameraPos + cameraFront, camera.Up);
}

void Character::ApplyRemoteState(const glm::vec3& pos,
    float yaw, float pitch, int block, int flags, uint8_t remoteSwingSeq)
{
    // 원격 팔 휘두르기 진행 감소 및 새 스윙 번호 반영
    if (hand_swing_ticks > 0)
        --hand_swing_ticks;

    if (!has_remote_swing_seq) {
        swing_seq = remoteSwingSeq;
        has_remote_swing_seq = true;
    }
    else {
        const uint8_t diff = static_cast<uint8_t>(remoteSwingSeq - swing_seq);
        if (diff > 0 && diff < 128) {
            swing_seq = remoteSwingSeq;
            hand_swing_ticks = HAND_SWING_TICKS;
        }
    }

    // 위치 덮어쓰기 전 수평 이동량 계산
    const glm::vec3 delta = pos - Position;

    Position = pos;

    // 0=걷기, 1=달리기, 2=웅크리기
    move_state = (flags >= 0 && flags <= 2) ? flags : 0;

    // 패킷의 yaw는 카메라 기준, 모델의 yaw는 반대 부호다.
    camera.Yaw = yaw;
    camera.Pitch = pitch;
    HeadYaw = -yaw;
    HeadPitch = pitch;

    // block은 BlockType이 아닌 슬롯 번호다.
    if (block >= 0 && block < 9 &&
        (block_kind != block || block_vertices.empty()))
    {
        block_kind = block;
        SetBlockVertices();
    }

    UpdateMotion(delta.x, delta.z);

    // 변경된 위치와 각도로 신체 위치를 다시 계산한다.
    PosUpdate();
}
