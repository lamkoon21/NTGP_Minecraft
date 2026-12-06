#ifndef MINECRAFT_CHARACTER_H
#define MINECRAFT_CHARACTER_H


#include <cstdint>
#include "../shader/shader.h"
#include "../camera/camera.h"
#include "../objreader/objRead.h"
#include "../block/blocktype.h"


class World;


class Character
{
private:
    GLuint VAO_block = 0, VAO_head = 0, VAO_body = 0, VAO_left_arm = 0, VAO_right_arm = 0, VAO_left_leg = 0, VAO_right_leg = 0;
    objRead characterReader[6];
    GLint HeadObj = characterReader[0].loadObj_normalize_center("resource/obj/character/character_head.obj");
    GLint BodyObj = characterReader[1].loadObj_normalize_center("resource/obj/character/character_body.obj");
    GLint LeftArmObj = characterReader[2].loadObj_normalize_center("resource/obj/character/character_left_arm.obj");
    GLint RightArmObj = characterReader[3].loadObj_normalize_center("resource/obj/character/character_right_arm.obj");
    GLint LeftLegObj = characterReader[4].loadObj_normalize_center("resource/obj/character/character_left_leg.obj");
    GLint RightLegObj = characterReader[5].loadObj_normalize_center("resource/obj/character/character_right_leg.obj");
    unsigned int VBO = 0;

    const float CHARACTER_SPEED[3] = { 0.072f, 0.094f, 0.03f };
    

    glm::vec3 HeadPos;
    glm::vec3 BodyPos;
    glm::vec3 LeftArmPos;
    glm::vec3 RightArmPos;
    glm::vec3 LeftLegPos;
    glm::vec3 RightLegPos;

    float BodyYaw = 0.0f;
    float HeadPitch = 0.0f;
    float HeadYaw = 0.0f;
    int dir_front = 0;
    int dir_left = 0;

    float limb_swing = 0.0f;
    float limb_swing_amount = 0.0f;
    bool motion_initialized = false;
    float walk_dist = 0.0f;
    float walk_bob = 0.0f;
    float crouch_amount = 0.0f;
    float sprint_fov = 0.0f;

    // Reference swing duration: about one third of a second at 60 Hz.
    static constexpr int HAND_SWING_TICKS = 15;
    int hand_swing_ticks = 0;
    uint8_t swing_seq = 0;
    bool has_remote_swing_seq = false;
    void StartHandSwing();
    float GetSwingProgress() const;
    glm::mat4 GetFirstPersonTransform(bool block) const;
    glm::mat4 GetRightArmTransform() const;

    int move_state = 0; // walk, run, crouch
    bool jump = false;
    int jump_cooldown = 0;

    float speedX = 0.0f;
    float speedY = 0.0f;
    float speedZ = 0.0f;
    const float MAX_SPEED = 10.0;
    const float GRAVITY_ACC = 8.9f;

    // OBJ vertices and joint offsets are authored in meters at scale 1.
    static constexpr float CHARACTER_HEIGHT = 1.8f;
    static constexpr float CROUCH_HEIGHT = 1.5f;
    static constexpr float CROUCH_BODY_DEG = 28.65f;
    static constexpr float CROUCH_ARM_DEG = 22.92f;
    float box_interval = 0.27f;
    World* world;
    bool IsCrouching() const { return !god_mode && move_state == 2; }
    float GetCurrentHeight() const;
    bool CanStandUp() const;
    void UpdateMotion(float dx, float dz);
    void PosUpdate();
    void PhysicsUpdate();
    void BlockUpdate();
    void SetBlockVertices();
    bool selectblock = false;
    glm::vec3 nextBlockPos = glm::vec3(0.0f);
    glm::vec3 selectBlockPos = glm::vec3(0.0f);
    bool mouse_left_state = false;
    bool mouse_right_state = false;
    float add_block_time = 0.0f;
    float del_block_time = 0.0f;
    BlockType blocks[9] = {
        BlockType::AIR,
        BlockType::GRASS,
        BlockType::DIRT,
        BlockType::STONE,
        BlockType::COBBLESTONE,
        BlockType::LOG_OAK,
        BlockType::PLACKS_OAK,
        BlockType::BRICK,
        BlockType::SAND,
    };
    int camera_mode = 0;
public:
    int block_kind = 0;
    bool god_mode = false;
    Camera camera;
    glm::vec3 Position;
    std::vector<float> block_vertices;

    Character();
    Character(World* world);
    Character(World* world, glm::vec3 position);
    ~Character();

    void Init();
    void RenderCollideBox(Shader* shader);
    void RenderUI(Shader* shader);
    void Render(Shader* shader);
    void MouseInput(bool left_state, bool right_state);
    void KeyboardInput(unsigned char key);
    void SpecialKeyboardInput(unsigned char key);
    void MouseWheelInput(int dir);
    void RenderBlock(Shader* shader, bool firstPerson = false);
    void RenderFirstPersonArm(Shader* shader);
    bool IsFirstPerson() const { return camera_mode == 0; }
    float GetFovOffset() const { return sprint_fov * 9.0f; }
    void SetPosition(const glm::vec3& pos);
    void Input();
    void ClearInput();
    void Update();
    glm::mat4 GetViewMatrix();

    // ApplyRemoteState 선언 - 수정(11/20)
    void ApplyRemoteState(const glm::vec3& pos,
        float yaw, float pitch, int block, int flags, uint8_t remoteSwingSeq);

    // 추가
    // 이동 패킷에 넣을 현재 이동 모드를 반환한다.
    // 0 = 걷기, 1 = 달리기, 2 = 웅크리기
    int GetMoveState() const { return move_state; }

    // 이동 패킷에 담을 팔 휘두르기 시작 번호 반환
    uint8_t GetSwingSeq() const { return swing_seq; }
};


#endif
