#pragma once
#include <gl/glm/glm.hpp>
#include <vector>

class Shader;
struct Mesh;
struct Character;

// ---------------------------------------------------------------
// 맵에 놓이는 물체들 + 충돌 계산
//   Box         : 밀 수 있는 상자 (중력 있음, 스위치를 누를 수 있음)
//   StaticBlock : 안 움직이는 블록 (바닥, 벽, 높은 턱) - 바닥도 블록이라 블록이 없는 곳은 떨어짐
//   Platform    : 같은 색 레버/스위치로 움직이는 발판 (문, 엘리베이터, 다리 모두 이것)
//   Lever       : 몸으로 밀어서 켜고 끄는 레버 (켜면 계속 유지)
//   Switch      : 캐릭터나 상자가 올라가 있는 동안만 눌리는 발판 스위치
// 같은 LinkColor 끼리 연결: 레버가 켜져 있거나 스위치가 하나라도 눌려 있으면 그 색 발판이 작동
//
// 위치(position)는 모두 "바닥면 가운데" 기준 (캐릭터와 같음)
// ---------------------------------------------------------------

// 캐릭터 충돌 크기 (방향과 상관없이 발바닥을 정사각형으로 취급)
const float CHAR_HALF = 0.35f;    // 발바닥 반폭
const float CHAR_HEIGHT = 1.65f;  // 키

enum class LinkColor { Yellow, Purple, Pink, White, Cyan, Red };
glm::vec3 linkColorRGB(LinkColor color);

// 축에 나란한 충돌 상자 (최소 좌표 ~ 최대 좌표)
struct AABB
{
    glm::vec3 min;
    glm::vec3 max;
};

// 바닥면 가운데 위치 + 크기 → AABB
AABB makeAABB(const glm::vec3& bottomCenter, const glm::vec3& size);
AABB characterAABB(const glm::vec3& feetPos);
bool overlap3D(const AABB& a, const AABB& b);   // 면끼리 딱 붙은 건 겹친 걸로 안 봄
bool overlapXZ(const AABB& a, const AABB& b);   // 위에서 봤을 때 겹치는지

// [축별 충돌 보정 - 캐릭터와 상자가 같이 쓰는 핵심 함수]
// moving 을 axis(0 = x, 1 = y, 2 = z) 방향으로 delta만큼 옮긴 뒤 solid 와 겹치면,
// 들어온 방향의 반대쪽 면에 딱 붙도록 되돌릴 양을 fix 에 넣고 true 를 반환
//   예) +x로 움직이다 겹침 → fix = solid의 왼쪽 면 - moving의 오른쪽 면 (음수 = 뒤로 밀림)
bool axisPushOut(const AABB& moving, int axis, float delta, const AABB& solid, float& fix);

struct Box
{
    glm::vec3 position = glm::vec3(0.0f);
    float size = 1.65f;          // 한 변 길이 (캐릭터 키와 같게)
    float velocityY = 0.0f;      // 떨어지는 속도
    bool onGround = true;

    AABB bounds() const { return makeAABB(position, glm::vec3(size)); }
};

// 블록 겉모습: Color 면 color 로 칠하고 (Level::draw),
// 나머지는 텍스처를 입혀서 그림 (Scene.cpp, 송진호)
enum class Material { Color, StoneFloor, StoneWall };

struct StaticBlock
{
    glm::vec3 position = glm::vec3(0.0f);
    glm::vec3 size = glm::vec3(1.0f);
    glm::vec3 color = glm::vec3(0.45f, 0.42f, 0.35f);
    Material material = Material::Color;

    AABB bounds() const { return makeAABB(position, size); }
};

struct Platform
{
    LinkColor color = LinkColor::Yellow;
    glm::vec3 startPos = glm::vec3(0.0f);              // 꺼져 있을 때 위치
    glm::vec3 moveDir = glm::vec3(0.0f, 1.0f, 0.0f);   // 켜지면 움직이는 방향 (세로 = (0,1,0), 가로 = (1,0,0) 또는 (0,0,1))
    float distance = 2.0f;                             // 움직이는 거리
    float speed = 2.0f;                                // 초당 칸
    glm::vec3 size = glm::vec3(2.0f, 0.3f, 2.0f);

    float offset = 0.0f;     // 지금 시작 위치에서 얼마나 움직였는지 (0 ~ distance)
    bool active = false;     // 연결된 레버/스위치가 켜져 있는지 (매 프레임 계산)

    // [송진호 추가] 왕복 발판: 켜져 있는 동안 양 끝을 계속 오감 (끝에서 잠깐 멈춤), 꺼지면 시작 위치로
    bool loop = false;
    bool returning = false;  // 지금 시작 위치 쪽으로 돌아가는 중인지
    float wait = 0.0f;       // 끝에서 멈춰 있는 시간

    glm::vec3 position() const { return startPos + moveDir * offset; }
    AABB bounds() const { return makeAABB(position(), size); }
};

struct Lever
{
    LinkColor color = LinkColor::Yellow;
    glm::vec3 position = glm::vec3(0.0f);
    int axis = 0;            // 미는 방향 축 (0 = x, 2 = z). 손잡이가 +쪽으로 넘어가면 켜짐, -쪽이면 꺼짐
    bool on = false;
    float angle = -0.6f;     // 손잡이 기울기 (라디안, -쪽 끝 ~ +쪽 끝). 직접 바꿀 필요 없음
    bool pushed = false;     // 이번 프레임에 캐릭터가 밀고 있는지 (안 밀면 원래 쪽으로 돌아감)
};
// 레버 받침 (낮아서 밀다 보면 올라섬) / 손잡이 끝 (기울기에 따라 위치가 바뀌는 단단한 판)
AABB leverBaseAABB(const Lever& lever);
AABB leverHandleAABB(const Lever& lever);

struct Switch
{
    LinkColor color = LinkColor::Purple;
    glm::vec3 position = glm::vec3(0.0f);
    glm::vec2 size = glm::vec2(1.2f, 1.2f);   // 가로(x), 세로(z) 크기
    bool pressed = false;
    float sink = 0.0f;       // 눌린 정도 (애니메이션용)
};

struct Level
{
    std::vector<Box> boxes;
    std::vector<StaticBlock> blocks;
    std::vector<Platform> platforms;
    std::vector<Lever> levers;
    std::vector<Switch> switches;

    void buildTestLevel();   // 테스트용 배치

    // 매 프레임, 캐릭터가 움직인 뒤 호출: 레버 → 스위치 → 발판 이동 → 상자 중력(y축 이동 + 보정)
    void update(float deltaTime, Character& a, Character& b);
    void draw(const Shader& shader, const Mesh& cube) const;

    // ----- 충돌 계산 (Character에서 사용) -----
    std::vector<AABB> walls() const;   // 캐릭터/상자가 통과 못 하는 것 (블록 + 발판 + 레버 받침, 상자·레버 손잡이 제외)
    std::vector<AABB> cameraBlockers() const;   // 카메라가 뚫고 들어가면 안 되는 것 (walls + 상자들)
    // 상자 하나를 한 축으로 밀기 (막히면 false). 상자 위에 서 있는 캐릭터는 같이 이동
    bool pushBox(Box& box, int axis, float delta, Character& other);
    // 레버 손잡이를 축 방향으로 delta만큼 밀기 (기울어진 쪽에서 반대쪽으로만 밀림, 아니면 false)
    //   중간을 넘기면 반대쪽으로 넘어가며 켜짐/꺼짐이 바뀜
    bool pushLever(Lever& lever, float delta);

    // [송진호 추가] 상호작용 키(파이어보이 E, 워터걸 /)로 레버 켜고 끄기
    //   pos 근처(가로 2칸, 높이 차 1칸 이내)에서 가장 가까운 레버를 반대 상태로 바꿈 (없으면 false)
    //   손잡이는 update()에서 새 상태 쪽으로 부드럽게 넘어감
    bool toggleNearestLever(const glm::vec3& pos);
};

// 캐릭터가 이 물체 윗면에 서 있는지
bool isStandingOn(const Character& c, const AABB& surface);
