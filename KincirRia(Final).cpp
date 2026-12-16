#include <glad/glad.h>
#include <GLFW/glfw3.h>
#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>
#include <iostream>
#include <cmath>
#include "imgui.h"
#include "imgui_impl_glfw.h"
#include "imgui_impl_opengl3.h"
#include <fstream> // to open the obj file
#include <sstream> // to split each line
#include <string>
#include <vector>
#include <algorithm> // std::min, std::max
#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h" // to read jpg files

// the texture pictures
const char* CABIN_TEX = "textures/texture_kayu.jpg";   // wood
const char* FLOOR_TEX = "textures/texture_rumput.jpg"; // grass
const char* WHEEL_TEX = "textures/texture_wheel.jpg";
const char* GLASS_TEX = "textures/texture_cabinglass.jpg";
const char* SKY_TEX = "textures/texture_langit.jpg";
const char* STAND_TEX = "textures/texture_TiangFerris.jpg";

// ===== KORA-KORA (objek .obj kedua) =====
const char* KORA_OBJ      = "Kora-Kora(scalefix).obj";               // taruh sefolder dengan FerisWheel.obj7
const char* KORA_SHIP_TEX = "textures/texture_korakora_kapal.jpg";   // tekstur kayu kapal
const char* KORA_BASE_TEX = "textures/texture_korakora_tiang.jpg";   // tekstur tiang/rangka

// ===== HERO CUBE (kubus watermark) =====
const char* HERO_TEX = "textures/Hero_Text.png";
const glm::vec3 HERO_POS(-0.8f, -0.5f, 1.0f);  // posisi di dunia (x, y, z), bebas diganti
const float HERO_SIZE = 0.5f;                  // ukuran sisi kubus
const float HERO_SPEED = 0.25f;                // radian per detik (0.25 = 1 putaran ~25 detik)

// ===== LIGHTING =====
const int NUM_WHEEL_BULBS = 8;                       // bohlam di pelek roda
const int NUM_LAMPS = 4;                             // 3 tiang lampu + 1 di dekat kora-kora
const int NUM_LIGHTS = NUM_WHEEL_BULBS + NUM_LAMPS;  // HARUS sama dengan NR_LIGHTS di shader
const float BLINK_SPEED = 6.0f;                      // kecepatan kedip
const float BULB_SIZE = 0.04f;                       // ukuran bola bohlam
const float MAX_DELTA_TIME = 0.05f;                  // batas deltaTime (anti frame-spike)

//Buat posisi titik 
const char* vertexShaderSource = R"(
#version 330 core

layout (location = 0) in vec3 aPos;
layout (location = 1) in vec3 aNormal;
layout (location = 2) in vec2 aUV;

out vec3 FragPos;
out vec3 Normal;
out vec2 uv;

uniform mat4 model;
uniform mat4 view;
uniform mat4 projection;

void main()
{
    vec4 worldPosition = model * vec4(aPos, 1.0);
    FragPos = worldPosition.xyz;
    Normal = mat3(transpose(inverse(model))) * aNormal;
    uv = aUV;
    gl_Position = projection * view * worldPosition;
}
)";
// Warna atau tampilan permukaan objek 
const char* fragmentShaderSource = R"(
#version 330 core
#define NR_LIGHTS 12   // harus sama dengan NUM_LIGHTS di C++ (8 bohlam roda + 4 tiang lampu)

in vec3 FragPos;
in vec3 Normal;
in vec2 uv;
out vec4 FragColor;

uniform sampler2D texture1;
uniform bool useTexture;
uniform vec3 objectColor;
uniform vec3 viewPos;

// cahaya bulan: cahaya utama, redup dan kebiruan
uniform vec3 lightPos;
uniform vec3 lightColor;

// lampu warna-warni berkedip: 8 di roda + 4 di tiang lampu
uniform vec3 bulbPos[NR_LIGHTS];
uniform vec3 bulbColor[NR_LIGHTS];

// untuk benda yang menyala sendiri (bohlam)
uniform bool isEmissive;
uniform vec3 emissiveColor;

// penanda bahwa yang digambar adalah langit
uniform bool isSky;

void main()
{
    if (isSky)
    {
        FragColor = vec4(texture(texture1, uv).rgb, 1.0);
        return;
    }

    if (isEmissive)
    {
        FragColor = vec4(emissiveColor, 1.0);
        return;
    }

    vec3 baseColor = useTexture ? texture(texture1, uv).rgb : objectColor;
    vec3 norm = normalize(Normal);
    vec3 viewDir = normalize(viewPos - FragPos);

    // Cahaya bulan: ambient + diffuse + specular
    float ambientStrength = 0.28;
    vec3 ambient = ambientStrength * lightColor;

    vec3 lightDir = normalize(lightPos - FragPos);
    float diff = max(dot(norm, lightDir), 0.0);
    vec3 diffuse = diff * lightColor;

    vec3 reflectDir = reflect(-lightDir, norm);
    float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
    vec3 specular = 0.22 * spec * lightColor;

    // Lampu warna-warni: diffuse + specular, makin jauh makin redup
    for (int i = 0; i < NR_LIGHTS; i++)
    {
        vec3 toLight = bulbPos[i] - FragPos;
        float dist = length(toLight);
        vec3 L = toLight / dist;
        //Efek pelemahan intensitas cahaya berdasarkan jarak
        float attenuation = 1.0 / (1.0 + 0.35 * dist + 0.44 * dist * dist);

        float d = max(dot(norm, L), 0.0);
        diffuse += attenuation * d * bulbColor[i];

        vec3 R = reflect(-L, norm);
        float s = pow(max(dot(viewDir, R), 0.0), 32.0);
        specular += attenuation * 0.4 * s * bulbColor[i];
    }

    vec3 result = (ambient + diffuse) * baseColor + specular;
    FragColor = vec4(result, 1.0);
}
)";

glm::vec3 cameraPos = glm::vec3(0.0f, 0.0f, 3.0f);
glm::vec3 cameraTarget = glm::vec3(0.0f, 0.0f, 0.0f);
glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);
int projectionMode = 1;
bool tabWasPressed = false;
bool cameraEnabled = true;
bool altWasPressed = false;
float lastX = 400.0f;
float lastY = 300.0f;
float yaw = -90.0f;
float pitch = 0.0f;
float FOV = 45.0f;

float sensitivity = 0.1f;
bool firstMouse = true;
glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);

void perspectiveHandler(glm::mat4& projection, GLFWwindow* window)
{
    bool tabPressed = glfwGetKey(window, GLFW_KEY_TAB) == GLFW_PRESS;
    if (tabPressed && !tabWasPressed)
    {
        projectionMode = (projectionMode == 1) ? 2 : 1;
    }

    tabWasPressed = tabPressed;

    if (projectionMode == 1)
    {
        ImGui::SliderFloat("Fiels of View", &FOV, 20.0f, 90.0f);
        projection = glm::perspective(
            glm::radians(FOV), 
            800.0f / 600.0f,
            0.1f,
            100.0f
        );
    }
    else
    {
        projection = glm::ortho(
            -4.0f, 4.0f,
            -3.0f, 3.0f,
            0.1f, 100.0f
        );
    }
}

void mouse_callback(GLFWwindow* window, double xpos, double ypos)
{
    if(!cameraEnabled){
        return;
    }

    if(firstMouse){
        lastX = xpos;
        lastY = ypos;
        firstMouse = false;
    }

    float xoffset = xpos - lastX;
    float yoffset = lastY - ypos;

    lastX = xpos;
    lastY = ypos;

    xoffset *= sensitivity;
    yoffset *= sensitivity;

    yaw += xoffset;
    pitch += yoffset;

    if (pitch >89.0f)
    pitch = 89.0f;

    if (pitch < -89.0f)
    pitch = -89.0f;

    cameraFront.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    cameraFront.y = sin(glm::radians(pitch));
    cameraFront.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));

    cameraFront = glm::normalize(cameraFront);
}

// one object from blender (Wheel, Stand, Gondola...)
struct Part
{
    std::string name;
    int first;          // first vertex of this part
    int count;          // how many vertices
    glm::vec3 min, max; // bounding box, used to find the center
};

// this is to import the obj, it works by reading the obj line by line
bool loadOBJ(const char* path, std::vector<float>& out, std::vector<Part>& parts)
{
    std::ifstream file(path);
    if (!file) return false;

    std::vector<glm::vec3> points;
    std::vector<glm::vec2> uvs;
    std::string line;

    while (std::getline(file, line))
    {
        std::stringstream ss(line);
        std::string type;
        ss >> type;

        if (type == "o") // new object
        {
            Part p;
            ss >> p.name;
            p.first = static_cast<int>(out.size() / 8); // 8 floats per vertex
            p.count = 0;
            p.min = glm::vec3(1e9f);
            p.max = glm::vec3(-1e9f);
            parts.push_back(p);
        }
        else if (type == "v") // vertex position
        {
            glm::vec3 v;
            ss >> v.x >> v.y >> v.z;
            points.push_back(v);
        }
        else if (type == "vt") // texture position (uv)
        {
            glm::vec2 t;
            ss >> t.x >> t.y;
            uvs.push_back(t);
        }
        else if (type == "f" && !parts.empty()) // face
        {
            std::vector<int> face, faceUV;
            std::string token;
            while (ss >> token) // token looks like vertex/uv/normal
            {
                face.push_back(std::stoi(token) - 1); // stoi stops at '/', obj starts at 1

                size_t slash = token.find('/');
                bool hasUV = slash != std::string::npos && slash + 1 < token.size() && token[slash + 1] != '/';
                faceUV.push_back(hasUV ? std::stoi(token.substr(slash + 1)) - 1 : -1);
            }

            // split faces with 4+ corners into triangles
            for (size_t i = 1; i + 1 < face.size(); i++)
            {
                size_t corners[3] = { 0, i, i + 1 };
                glm::vec3 v0 = points[face[corners[0]]];
                glm::vec3 v1 = points[face[corners[1]]];
                glm::vec3 v2 = points[face[corners[2]]];
                glm::vec3 crossNormal = glm::cross(v1 - v0, v2 - v0);
                glm::vec3 normal = glm::length(crossNormal) > 0.000001f
                    ? glm::normalize(crossNormal)
                    : glm::vec3(0.0f, 1.0f, 0.0f);

                for (size_t c : corners)
                {
                    glm::vec3 v = points[face[c]];
                    glm::vec2 t = faceUV[c] >= 0 ? uvs[faceUV[c]] : glm::vec2(0.0f);
                    out.push_back(v.x);
                    out.push_back(v.y);
                    out.push_back(v.z);
                    out.push_back(normal.x);
                    out.push_back(normal.y);
                    out.push_back(normal.z);
                    out.push_back(t.x);
                    out.push_back(t.y);

                    Part& p = parts.back();
                    p.min = glm::min(p.min, v);
                    p.max = glm::max(p.max, v);
                    p.count++;
                }
            }
        }
    }
    return !parts.empty();
}

// load a picture and send it to the gpu
unsigned int loadTexture(const char* path)
{
    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);

    // repeat the picture and keep it smooth
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_set_flip_vertically_on_load(true); // opengl reads pictures upside down

    int w, h, ch;
    unsigned char* data = stbi_load(path, &w, &h, &ch, 0);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    if (data)
    {
        GLenum format = (ch == 1) ? GL_RED : (ch == 3) ? GL_RGB : GL_RGBA;
        glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, format, GL_UNSIGNED_BYTE, data);
    }
    else
    {
        // pink means the picture wasnt found
        std::cerr << "Failed to load texture: " << path << "\n";
        unsigned char pink[3] = { 255, 0, 255 };
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, pink);
    }

    glGenerateMipmap(GL_TEXTURE_2D);
    stbi_image_free(data);
    return tex;
}

static void addFace(std::vector<float>& v, glm::vec3 a, glm::vec3 b, glm::vec3 c, glm::vec3 d, glm::vec3 n)
{
    glm::vec3 P[6] = { a, b, c, a, c, d };
    glm::vec2 T[6] = { {0,0}, {1,0}, {1,1}, {0,0}, {1,1}, {0,1} };
    for (int i = 0; i < 6; i++)
    {
        v.insert(v.end(), { P[i].x, P[i].y, P[i].z, n.x, n.y, n.z, T[i].x, T[i].y });
    }
}

std::vector<float> buildCube()
{
    std::vector<float> v;
    addFace(v, {-.5f,-.5f, .5f}, { .5f,-.5f, .5f}, { .5f, .5f, .5f}, {-.5f, .5f, .5f}, { 0, 0, 1});
    addFace(v, { .5f,-.5f,-.5f}, {-.5f,-.5f,-.5f}, {-.5f, .5f,-.5f}, { .5f, .5f,-.5f}, { 0, 0,-1});
    addFace(v, { .5f,-.5f, .5f}, { .5f,-.5f,-.5f}, { .5f, .5f,-.5f}, { .5f, .5f, .5f}, { 1, 0, 0});
    addFace(v, {-.5f,-.5f,-.5f}, {-.5f,-.5f, .5f}, {-.5f, .5f, .5f}, {-.5f, .5f,-.5f}, {-1, 0, 0});
    addFace(v, {-.5f, .5f, .5f}, { .5f, .5f, .5f}, { .5f, .5f,-.5f}, {-.5f, .5f,-.5f}, { 0, 1, 0});
    addFace(v, {-.5f,-.5f,-.5f}, { .5f,-.5f,-.5f}, { .5f,-.5f, .5f}, {-.5f,-.5f, .5f}, { 0,-1, 0});
    return v;
}

//buildSkySphere -> fungsi untuk membuat bola 
std::vector<float> buildSkySphere(int stacks, int slices)
{
    std::vector<float> v;
    const float PI = 3.14159265f;

    auto point = [&](int i, int j, glm::vec3& p, glm::vec2& t)
    {
        float u = (float)j / slices;
        float w = (float)i / stacks;
        float phi = w * PI, theta = u * 2.0f * PI;
        p = glm::vec3(sin(phi) * cos(theta), cos(phi), sin(phi) * sin(theta));
        t = glm::vec2(u, 1.0f - w);
    };
    auto push = [&](glm::vec3 p, glm::vec2 t)
    {
        glm::vec3 n = -p;
        v.insert(v.end(), { p.x, p.y, p.z, n.x, n.y, n.z, t.x, t.y });
    };

    for (int i = 0; i < stacks; i++)
        for (int j = 0; j < slices; j++)
        {
            glm::vec3 pa, pb, pc, pd;
            glm::vec2 ta, tb, tc, td;
            point(i, j, pa, ta);     point(i + 1, j, pb, tb);
            point(i + 1, j + 1, pc, tc); point(i, j + 1, pd, td);
            push(pa, ta); push(pb, tb); push(pc, tc);
            push(pa, ta); push(pc, tc); push(pd, td);
        }
    return v;
}

// warna bohlam: warna bergeser + kedip on/off, dihitung dari waktu
glm::vec3 blinkColor(int idx, float t)
{
    static const glm::vec3 palette[6] = {
        {1.0f, 0.15f, 0.15f}, {1.0f, 0.6f, 0.1f}, {1.0f, 0.95f, 0.2f},
        {0.2f, 1.0f, 0.3f},   {0.2f, 0.6f, 1.0f}, {0.9f, 0.2f, 1.0f}
    };
    glm::vec3 color = palette[(idx + (int)(t * 2.0f)) % 6];
    float blink = (std::sin(t * BLINK_SPEED + idx * 0.9f) > -0.2f) ? 1.0f : 0.12f;
    return color * blink; //Warna dari palette dikalikan dengan nilai kedipan sehingga menghasilkan efek warna-warni yang terang dan redup.
}

// bola kecil untuk bohlam (format sama: posisi 3, normal 3, UV 2)
std::vector<float> buildSphere(int stacks, int sectors)
{
    std::vector<float> v;
    const float PI = 3.14159265f;
    auto point = [&](int i, int j, float out[8]) {
        float phi = PI * i / stacks;
        float theta = 2.0f * PI * j / sectors;
        out[0] = std::sin(phi) * std::cos(theta);
        out[1] = std::cos(phi);
        out[2] = std::sin(phi) * std::sin(theta);
        out[3] = out[0]; out[4] = out[1]; out[5] = out[2]; // normal = arah dari pusat bola
        out[6] = (float)j / sectors;
        out[7] = (float)i / stacks;
    };
    for (int i = 0; i < stacks; i++)
        for (int j = 0; j < sectors; j++)
        {
            float A[8], B[8], C[8], D[8];
            point(i, j, A); point(i + 1, j, B); point(i + 1, j + 1, C); point(i, j + 1, D);
            const float* tri[6] = { A, D, C, A, C, B };
            for (int k = 0; k < 6; k++)
                v.insert(v.end(), tri[k], tri[k] + 8);
        }
    return v;
}

// helper: kirim data (pos3 + normal3 + uv2 per titik) ke GPU, hasilnya VAO
// (isinya sama persis dengan yang kalian tulis manual untuk wheel/floor/cube)
unsigned int makeVAO(const std::vector<float>& data, unsigned int& vbo)
{
    unsigned int vao;
    glGenVertexArrays(1, &vao);
    glGenBuffers(1, &vbo);
    glBindVertexArray(vao);
    glBindBuffer(GL_ARRAY_BUFFER, vbo);
    glBufferData(GL_ARRAY_BUFFER, data.size() * sizeof(float), data.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);
    return vao;
}

int main(){
    float lastFrame = 0.0f;
    float wheelAngle = 0.0f;
    float lightTimer = 0.0f;    // jam animasi kedip lampu
    float koraSwingTime = 0.0f; // jam khusus ayunan kora-kora (naik pakai deltaTime)
    float heroAngle = 0.0f;   // sudut putar kubus
    if(!glfwInit()){
        std::cerr << "Failed to initialize GLFW";
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(800, 600, "kincir ria", NULL, NULL);
    if (window == NULL) {
        std::cerr << "Couldnt create window";
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window); 
    // Aktifkan V-Sync
    glfwSwapInterval(1);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD!" << std::endl;
        glfwTerminate();
        return 1;
    }

    glViewport(0, 0, 800, 600);
    glEnable(GL_DEPTH_TEST);

    IMGUI_CHECKVERSION();
    ImGui::CreateContext();
    ImGui::StyleColorsDark();
    ImGui_ImplGlfw_InitForOpenGL(window, true);
    ImGui_ImplOpenGL3_Init("#version 330");

    // The test cube has no per-vertex normals or UVs; use a constant normal.
    glVertexAttrib3f(1, 0.0f, 0.0f, 1.0f);
    glVertexAttrib2f(2, 0.0f, 0.0f);

    // load the ferris wheel obj
    std::vector<float> wheelVertices;
    std::vector<Part> wheelParts;
    if (!loadOBJ("FerisWheel.obj", wheelVertices, wheelParts))
        std::cerr << "Couldnt open FerisWheel.obj \n";

    // send the ferris wheel to the gpu, with its own VAO and VBO
    unsigned int wheelVAO, wheelVBO;
    glGenVertexArrays(1, &wheelVAO);
    glGenBuffers(1, &wheelVBO);
    glBindVertexArray(wheelVAO);
    glBindBuffer(GL_ARRAY_BUFFER, wheelVBO);
    glBufferData(GL_ARRAY_BUFFER, wheelVertices.size() * sizeof(float), wheelVertices.data(), GL_STATIC_DRAW);
    // OBJ vertex: position(3), normal(3), UV(2)
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(3*sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(6*sizeof(float)));
    glEnableVertexAttribArray(2);

    // ===== load Kora-Kora (.obj ke-2) =====
    // Model ini isinya 2 object: "Ship" (kapal yang berayun) dan "Base" (rangka diam).
    std::vector<float> koraVertices;
    std::vector<Part> koraParts;
    if (!loadOBJ(KORA_OBJ, koraVertices, koraParts))
        std::cerr << "Couldnt open " << KORA_OBJ << "\n";
    unsigned int koraVBO;
    unsigned int koraVAO = makeVAO(koraVertices, koraVBO);

    // Di Blender modelnya tidak ada di titik (0,0,0), jadi kita hitung:
    //  koraAnchor = titik tengah-bawah rangka  -> ini kita geser ke lantai
    //  koraPivot  = titik poros ayunan (as di puncak rangka)
    glm::vec3 koraAnchor(0.0f), koraPivot(0.0f);
    for (const Part& p : koraParts)
        if (p.name == "Base")
        {
            glm::vec3 c = (p.min + p.max) * 0.5f;
            koraAnchor = glm::vec3(c.x, p.min.y, c.z);
            koraPivot  = glm::vec3(c.x, 1.9087f, c.z); // 1.9087 = tinggi as ayunan di model
        }

    // the grass floor, x y z then u v
    // Floor vertex: position(3), normal(3), UV(2).
    float floorVertices[] = {
        -15.0f, 0.0f,  15.0f,  0.0f, 1.0f, 0.0f,   0.0f,  0.0f,
        15.0f, 0.0f,  15.0f,  0.0f, 1.0f, 0.0f,  15.0f,  0.0f,
        15.0f, 0.0f, -15.0f,  0.0f, 1.0f, 0.0f,  15.0f, 15.0f,

        -15.0f, 0.0f,  15.0f,  0.0f, 1.0f, 0.0f,   0.0f,  0.0f,
        15.0f, 0.0f, -15.0f,  0.0f, 1.0f, 0.0f,  15.0f, 15.0f,
        -15.0f, 0.0f, -15.0f,  0.0f, 1.0f, 0.0f,   0.0f, 15.0f
    };

    unsigned int floorVAO, floorVBO;
    glGenVertexArrays(1, &floorVAO);
    glGenBuffers(1, &floorVBO);
    glBindVertexArray(floorVAO);
    glBindBuffer(GL_ARRAY_BUFFER, floorVBO);
    glBufferData(GL_ARRAY_BUFFER, sizeof(floorVertices), floorVertices, GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(3*sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(6*sizeof(float)));
    glEnableVertexAttribArray(2);

    // kubus untuk loket dan tiang lampu
    std::vector<float> cubeVertices = buildCube();
    unsigned int cubeVAO, cubeVBO;
    glGenVertexArrays(1, &cubeVAO);
    glGenBuffers(1, &cubeVBO);
    glBindVertexArray(cubeVAO);
    glBindBuffer(GL_ARRAY_BUFFER, cubeVBO);
    glBufferData(GL_ARRAY_BUFFER, cubeVertices.size() * sizeof(float), cubeVertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(3*sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(6*sizeof(float)));
    glEnableVertexAttribArray(2);

    // bola kecil untuk bohlam
    std::vector<float> sphereVertices = buildSphere(10, 14); //buat bikin bentuk bola dengan 10 stack dan 14 sectors 
    int sphereCount = (int)(sphereVertices.size() / 8);
    unsigned int sphereVBO;
    unsigned int sphereVAO = makeVAO(sphereVertices, sphereVBO);

    //buat bola langit
    std::vector<float> skyVertices = buildSkySphere(32, 64);
    int skyCount = (int)(skyVertices.size() / 8);
    unsigned int skyVAO, skyVBO;
    glGenVertexArrays(1, &skyVAO);
    glGenBuffers(1, &skyVBO);
    glBindVertexArray(skyVAO);
    glBindBuffer(GL_ARRAY_BUFFER, skyVBO);
    glBufferData(GL_ARRAY_BUFFER, skyVertices.size() * sizeof(float), skyVertices.data(), GL_STATIC_DRAW);
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(3*sizeof(float)));
    glEnableVertexAttribArray(1);
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8*sizeof(float), (void*)(6*sizeof(float)));
    glEnableVertexAttribArray(2);

    // the middle of the wheel, it spins around this point
    glm::vec3 wheelCenter(0.0f);
    float wheelRadius = 1.0f;   // jari-jari roda (dari bounding box)
    float wheelFrontX = 0.0f;   // sisi depan roda, tempat bohlam dipasang
    for (const Part& p : wheelParts)
    {
        if (p.name == "Wheel")
        {
            wheelCenter = (p.min + p.max) * 0.5f;
            wheelRadius = std::max(p.max.y - p.min.y, p.max.z - p.min.z) * 0.5f;
            wheelFrontX = p.min.x - 0.03f;
        }
    }

    unsigned int vertexShader;
    vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &vertexShaderSource, NULL);
    glCompileShader(vertexShader);

    unsigned int fragmentShader;
    fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fragmentShaderSource, NULL);
    glCompileShader(fragmentShader);

    int suscessV;
    glGetShaderiv(vertexShader, GL_COMPILE_STATUS, &suscessV);
    if (!suscessV)
    {
        char infoLog[512];
        glGetShaderInfoLog(vertexShader, 512, NULL, infoLog);
        std::cerr << "Vertex shader compilation failed! \n";
        std::cerr << infoLog;
        return 1;
    }

    int suscessF;
    glGetShaderiv(fragmentShader, GL_COMPILE_STATUS, &suscessF);
    if (!suscessF)
    {
        char infoLog[512];
        glGetShaderInfoLog(fragmentShader, 512, NULL, infoLog);
        std::cerr << "Fragment shader compilation failed! \n";
        std::cerr << infoLog;
        return 1;
    }

    unsigned int shaderProgram;
    shaderProgram = glCreateProgram();
    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);

    int suscess;
    glGetProgramiv(shaderProgram, GL_LINK_STATUS, &suscess);
    if(!suscess)
    {
        char infoLog[512];
        glGetProgramInfoLog(shaderProgram, 512, NULL, infoLog);

        std::cerr << "failed to link shader \n";
        std::cerr << infoLog;
        return 1;
    }

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);
    
    //Mengambil lokasi uniform dari setiap variabel agar bs dikirim atau diatur nilainya dari program
    int modelLoc = glGetUniformLocation(shaderProgram, "model");
    int useTextureLoc = glGetUniformLocation(shaderProgram, "useTexture");
    int textureLoc = glGetUniformLocation(shaderProgram, "texture1");
    int objectColorLoc = glGetUniformLocation(shaderProgram, "objectColor");
    int lightPosLoc = glGetUniformLocation(shaderProgram, "lightPos");
    int viewPosLoc = glGetUniformLocation(shaderProgram, "viewPos");
    int lightColorLoc = glGetUniformLocation(shaderProgram, "lightColor");
    int isSkyLoc = glGetUniformLocation(shaderProgram, "isSky");
    int isEmissiveLoc = glGetUniformLocation(shaderProgram, "isEmissive");
    int emissiveColorLoc = glGetUniformLocation(shaderProgram, "emissiveColor");

    // load the pictures once
    unsigned int cabinTex = loadTexture(CABIN_TEX);
    unsigned int floorTex = loadTexture(FLOOR_TEX);
    unsigned int wheelTex = loadTexture(WHEEL_TEX);
    unsigned int glassTex = loadTexture(GLASS_TEX);
    unsigned int skyTex= loadTexture(SKY_TEX);
    unsigned int standTex = loadTexture(STAND_TEX);
    unsigned int koraShipTex = loadTexture(KORA_SHIP_TEX);
    unsigned int koraBaseTex = loadTexture(KORA_BASE_TEX);
    unsigned int heroTex = loadTexture(HERO_TEX);

    glm::mat4 view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);
    int viewLoc = glGetUniformLocation(shaderProgram, "view");

    int projectionLoc = glGetUniformLocation(shaderProgram, "projection");
    glm::mat4 projection;

    const float floorY = -1.47f;
    // posisi tiang lampu (dipakai untuk menggambar DAN untuk posisi cahaya)
    glm::vec3 lampPos[NUM_LAMPS] = {
        {-1.5f, floorY, 2.5f}, {0.0f, floorY, 3.0f}, {1.5f, floorY, 2.5f},
        {3.0f, floorY, -1.8f}   // lampu untuk menerangi kora-kora
    };

    while (!glfwWindowShouldClose(window))
    {
        float time = glfwGetTime();
        float currentFrame = glfwGetTime();
        float deltaTime = currentFrame-lastFrame;
        lastFrame = currentFrame;
        deltaTime = std::min(deltaTime, MAX_DELTA_TIME); // anti frame spike

        float cameraSpeed = 2.5f * deltaTime;
        glfwPollEvents();
        bool altPressed = glfwGetKey(window, GLFW_KEY_LEFT_ALT) == GLFW_PRESS;

        if (altPressed && !altWasPressed)
        {
            cameraEnabled = !cameraEnabled;

            if (cameraEnabled)
            {
                glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);
                firstMouse = true;
            }
            else
            {
                glfwSetInputMode(window,GLFW_CURSOR, GLFW_CURSOR_NORMAL);
            }
        }

        altWasPressed = altPressed;

        ImGui_ImplOpenGL3_NewFrame();
        ImGui_ImplGlfw_NewFrame();
        ImGui::NewFrame();

        glClearColor(0.02f, 0.03f, 0.08f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);
        glUseProgram(shaderProgram);
        glActiveTexture(GL_TEXTURE0);
        glUniform1i(textureLoc, 0);
        glUniform3f(lightPosLoc, 3.5f, 5.0f, 2.5f);
        glUniform3fv(viewPosLoc, 1, glm::value_ptr(cameraPos));
        glUniform3f(lightColorLoc, 0.28f, 0.34f, 0.55f); // cahaya bulan
        glUniform3f(objectColorLoc, 0.85f, 0.32f, 0.16f);

        glm::vec3 cameraRight = glm::normalize(glm::cross(cameraFront, cameraUp));

        if(glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        {
            cameraPos += cameraFront * cameraSpeed;
        }
        if(glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        {
            cameraPos -= cameraFront * cameraSpeed;
        }
        if(glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        {
            cameraPos -= cameraRight * cameraSpeed;
        }
        if(glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        {
            cameraPos += cameraRight * cameraSpeed;
        }
        if(glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        {
            glfwSetWindowShouldClose(window, true);
        }

        view = glm::lookAt(cameraPos, cameraPos + cameraFront, cameraUp);

        perspectiveHandler(projection, window);
        glUniformMatrix4fv(viewLoc, 1, GL_FALSE, glm::value_ptr(view));
        glUniformMatrix4fv(projectionLoc, 1, GL_FALSE, glm::value_ptr(projection));

        glDepthMask(GL_FALSE);
        glUniform1i(isSkyLoc, true);
        glm::mat4 skyModel = glm::translate(glm::mat4(1.0f), cameraPos);
        skyModel = glm::scale(skyModel, glm::vec3(50.0f)); // far plane kamu 100, jadi radius harus di bawah itu
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(skyModel));
        glBindTexture(GL_TEXTURE_2D, skyTex);
        glBindVertexArray(skyVAO);
        glDrawArrays(GL_TRIANGLES, 0, skyCount);
        glUniform1i(isSkyLoc, false);
        glDepthMask(GL_TRUE);

        glm::mat4 model = glm::mat4(1.0f);
        glm::mat4 modelB = glm::mat4(1.0f);

        model = glm::translate(model, glm::vec3(5.0f, 0.0f, 0.0f));
        model = glm::rotate(model, time,glm::vec3(0.0f, 1.0f, 0.0f));
        modelB = glm::translate(modelB, glm::vec3(-5.0, 0.0f, 0.2f));

        glUniform1i(useTextureLoc, false);
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(model));
        glDrawArrays(GL_TRIANGLES, 0, 36);
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(modelB));
        glDrawArrays(GL_TRIANGLES, 0, 36);

        // place the ferris wheel in front of the camera and turn it to face us
        glm::mat4 base = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -0.9f, -2.0f));
        base = glm::rotate(base, glm::radians(90.0f), glm::vec3(0.0f, 1.0f, 0.0f));

        // spinning animation, change 0.5f to make it faster or slower
        // DeltaTime-based rotation: same speed even when FPS changes.
        wheelAngle += deltaTime * 0.5f;
        glm::mat4 spin = glm::rotate(glm::mat4(1.0f), wheelAngle, glm::vec3(1.0f, 0.0f, 0.0f));

        // ===== LIGHTING: posisi & warna semua lampu =====
        lightTimer += deltaTime; // animasi kedip berbasis deltaTime
        glm::vec3 lightPositions[NUM_LIGHTS];
        glm::vec3 lightColors[NUM_LIGHTS];

        // 8 bohlam di pelek roda: ikut berputar bersama roda (transformasi hierarkis)
        for (int i = 0; i < NUM_WHEEL_BULBS; i++)
        {
            float a = glm::radians(360.0f / NUM_WHEEL_BULBS * i);
            glm::vec3 local(wheelFrontX,
                            wheelCenter.y + wheelRadius * std::cos(a),
                            wheelCenter.z + wheelRadius * std::sin(a));
            glm::vec3 rotated = wheelCenter + glm::vec3(spin * glm::vec4(local - wheelCenter, 1.0f));
            lightPositions[i] = glm::vec3(base * glm::vec4(rotated, 1.0f));
            lightColors[i] = blinkColor(i, lightTimer); //sumber warna buat bohlam 
        }
        // lampu kuning di tiang lampu
        for (int i = 0; i < NUM_LAMPS; i++)
        { 
            lightPositions[NUM_WHEEL_BULBS + i] = lampPos[i] + glm::vec3(0.0f, 1.7f, 0.0f);
            lightColors[NUM_WHEEL_BULBS + i] = glm::vec3(1.0f, 0.8f, 0.4f); //warna kuning 
        }
        glUniform3fv(glGetUniformLocation(shaderProgram, "bulbPos"), NUM_LIGHTS, glm::value_ptr(lightPositions[0])); //posisi bohlam
        glUniform3fv(glGetUniformLocation(shaderProgram, "bulbColor"), NUM_LIGHTS, glm::value_ptr(lightColors[0])); // warna bohlam 

        // draw the floor just under the stand
        glm::mat4 floorModel = glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -1.47f, 0.0f));
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(floorModel));
        glUniform1i(useTextureLoc, true);
        glBindTexture(GL_TEXTURE_2D, floorTex);
        glBindVertexArray(floorVAO);
        glDrawArrays(GL_TRIANGLES, 0, 6);

        glBindTexture(GL_TEXTURE_2D, cabinTex); // wood for the gondolas
        glBindVertexArray(wheelVAO);
        for (const Part& p : wheelParts)
        {
            glm::mat4 partModel = base;
            if (p.name == "Wheel")
            {
                partModel = glm::translate(base, wheelCenter) * spin;
                partModel = glm::translate(partModel, -wheelCenter);
            }
            else if (p.name.rfind("Gondola", 0) == 0)
            {
                glm::vec3 hook = (p.min + p.max) * 0.5f + glm::vec3(0.0f, 0.119f, 0.0f);
                glm::vec3 newHook = wheelCenter + glm::vec3(spin * glm::vec4(hook - wheelCenter, 1.0f));
                partModel = glm::translate(base, newHook - hook);
            }

            bool isGondola = p.name.rfind("Gondola", 0) == 0;
            bool isWheel   = p.name == "Wheel";
            bool isStand   = p.name == "Stand";
            bool isGlass   = p.name.find("Glass") != std::string::npos ||
                             p.name.find("Kaca")  != std::string::npos;

            if (isGlass)        { glBindTexture(GL_TEXTURE_2D, glassTex); glUniform1i(useTextureLoc, true); }
            else if (isWheel)   { glBindTexture(GL_TEXTURE_2D, wheelTex); glUniform1i(useTextureLoc, true); }
            else if (isGondola) { glBindTexture(GL_TEXTURE_2D, cabinTex); glUniform1i(useTextureLoc, true); }
            else if (isStand)   { glBindTexture(GL_TEXTURE_2D, standTex); glUniform1i(useTextureLoc, true); }
            else                { glUniform1i(useTextureLoc, false); }

            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(partModel));
            glDrawArrays(GL_TRIANGLES, p.first, p.count);
        }

        auto drawBox = [&](glm::vec3 pos, glm::vec3 size, unsigned int tex, glm::vec3 color)
        {
        glm::mat4 m = glm::translate(glm::mat4(1.0f), pos);
        m = glm::scale(m, size);
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(m));
        if (tex) { glBindTexture(GL_TEXTURE_2D, tex); glUniform1i(useTextureLoc, true); }
        else     { glUniform3f(objectColorLoc, color.x, color.y, color.z); glUniform1i(useTextureLoc, false); }
        glDrawArrays(GL_TRIANGLES, 0, 36);
        };

        // ===== LIGHTING: bohlam di roda dibuat menyala (bola kecil) =====
        glBindVertexArray(sphereVAO);
        glUniform1i(isEmissiveLoc, true);
        for (int i = 0; i < NUM_WHEEL_BULBS; i++)
        {
            glm::mat4 bm = glm::translate(glm::mat4(1.0f), lightPositions[i]);
            bm = glm::scale(bm, glm::vec3(BULB_SIZE));
            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(bm));
            glUniform3fv(emissiveColorLoc, 1, glm::value_ptr(lightColors[i]));
            glDrawArrays(GL_TRIANGLES, 0, sphereCount);
        }
        glUniform1i(isEmissiveLoc, false);

        // ===== KORA-KORA: tekstur + animasi ayunan + hierarki =====
        koraSwingTime += deltaTime;                                  // sudah di-clamp di atas
        // Ayunan pendulum: sudut = amplitudo * sin(waktu). Ubah 55 (derajat) / 1.2 (kecepatan) sesukanya.
        float koraSwing = glm::radians(55.0f) * sin(koraSwingTime * 1.2f);

        // PARENT: geser ke lantai (4, floorY, -3.5), perbesar 2x, titik bawah rangka jadi pusat
        glm::mat4 koraRoot = glm::translate(glm::mat4(1.0f), glm::vec3(4.0f, floorY, -3.5f));
        koraRoot = glm::scale(koraRoot, glm::vec3(2.0f));
        koraRoot = glm::translate(koraRoot, -koraAnchor);

        glBindVertexArray(koraVAO);
        glUniform1i(useTextureLoc, true);
        for (const Part& p : koraParts)
        {
            glm::mat4 partModel = koraRoot;                          // Base: diam
            if (p.name == "Ship")
            {
                // CHILD: putar kapal di titik poros: pindah ke poros -> putar (sumbu Z) -> balik
                partModel = glm::translate(koraRoot, koraPivot);
                partModel = glm::rotate(partModel, koraSwing, glm::vec3(0.0f, 0.0f, 1.0f));
                partModel = glm::translate(partModel, -koraPivot);
                glBindTexture(GL_TEXTURE_2D, koraShipTex);
            }
            else
            {
                glBindTexture(GL_TEXTURE_2D, koraBaseTex);
            }
            glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(partModel));
            glDrawArrays(GL_TRIANGLES, p.first, p.count);
        }

        glBindVertexArray(cubeVAO);

        // ===== HERO CUBE: kubus watermark yang berputar pelan =====
        heroAngle += deltaTime * HERO_SPEED;                       // berbasis deltaTime, kecepatan stabil
        glm::mat4 heroModel = glm::translate(glm::mat4(1.0f), HERO_POS);          // 3) pindah ke posisi
        heroModel = glm::rotate(heroModel, heroAngle, glm::vec3(0.0f, 1.0f, 0.0f)); // 2) putar sumbu Y
        heroModel = glm::scale(heroModel, glm::vec3(HERO_SIZE));                   // 1) kecilkan dulu
        glUniformMatrix4fv(modelLoc, 1, GL_FALSE, glm::value_ptr(heroModel));
        glBindTexture(GL_TEXTURE_2D, heroTex);
        glUniform1i(useTextureLoc, true);
        glDrawArrays(GL_TRIANGLES, 0, 36);                         // 36 titik = 6 sisi x 2 segitiga x 3

        // OBJEK 1: LOKET TIKET
        glm::vec3 booth(-3.0f, floorY, 1.5f);
        drawBox(booth + glm::vec3(0.0f, 0.45f, 0.0f),  glm::vec3(1.0f, 0.9f, 0.8f),   cabinTex, glm::vec3(0));            // badan kayu
        drawBox(booth + glm::vec3(0.0f, 0.96f, 0.0f),  glm::vec3(1.25f, 0.12f, 1.05f), 0, glm::vec3(0.75f, 0.15f, 0.12f)); // atap merah
        drawBox(booth + glm::vec3(0.0f, 0.60f, 0.41f), glm::vec3(0.5f, 0.3f, 0.02f),  glassTex, glm::vec3(0));            // jendela kaca
        drawBox(booth + glm::vec3(0.0f, 0.43f, 0.48f), glm::vec3(0.7f, 0.05f, 0.2f),  cabinTex, glm::vec3(0));

        // OBJEK 2: TIANG LAMPU
        for (int i = 0; i < NUM_LAMPS; i++)
        {
            drawBox(lampPos[i] + glm::vec3(0.0f, 0.8f, 0.0f), glm::vec3(0.06f, 1.6f, 0.06f), 0, glm::vec3(0.15f, 0.15f, 0.17f)); // tiang
            glUniform1i(isEmissiveLoc, true);                       // bohlam menyala sendiri
            glUniform3f(emissiveColorLoc, 1.0f, 0.85f, 0.5f); //warna yang ditampilkan ketika emissice aktif
            drawBox(lampPos[i] + glm::vec3(0.0f, 1.7f, 0.0f), glm::vec3(0.22f), 0, glm::vec3(1.0f, 0.9f, 0.5f));
            glUniform1i(isEmissiveLoc, false);
        }

        glUniform3f(objectColorLoc, 0.85f, 0.32f, 0.16f);
        glUniform1i(useTextureLoc, false); // return to the plain material for cubes


        ImGui::Begin("Camera Controls");
        ImGui::Text("Projection Mode");
        if (ImGui::Button("Perspective"))
        {
            projectionMode = 1;
        }

        if (ImGui::Button("Orthographic"))
        {
            projectionMode = 2;
        }

        static bool vsync = true;
        if (ImGui::Checkbox("V-Sync", &vsync))
            glfwSwapInterval(vsync ? 1 : 0);
        ImGui::Text("FPS: %.0f | dt: %.4f s", ImGui::GetIO().Framerate, deltaTime);

        ImGui::End();
        ImGui::Render();
        ImGui_ImplOpenGL3_RenderDrawData(ImGui::GetDrawData());
        glfwSwapBuffers(window);
        }

    glDeleteTextures(1, &heroTex);
    glDeleteVertexArrays(1, &wheelVAO);
    glDeleteBuffers(1, &wheelVBO);
    glDeleteVertexArrays(1, &floorVAO);
    glDeleteBuffers(1, &floorVBO);
    glDeleteTextures(1, &cabinTex);
    glDeleteTextures(1, &floorTex);
    glDeleteVertexArrays(1, &cubeVAO);
    glDeleteBuffers(1, &cubeVBO);
    glDeleteTextures(1, &wheelTex);
    glDeleteTextures(1, &glassTex);
    glDeleteVertexArrays(1, &skyVAO);
    glDeleteBuffers(1, &skyVBO);
    glDeleteTextures(1, &skyTex);
    glDeleteTextures(1, &standTex);
    glDeleteVertexArrays(1, &sphereVAO);
    glDeleteBuffers(1, &sphereVBO);
    glDeleteVertexArrays(1, &koraVAO);
    glDeleteBuffers(1, &koraVBO);
    glDeleteTextures(1, &koraShipTex);
    glDeleteTextures(1, &koraBaseTex);
    glDeleteProgram(shaderProgram);
    ImGui_ImplOpenGL3_Shutdown();
    ImGui_ImplGlfw_Shutdown();
    ImGui::DestroyContext();
    glfwTerminate();
    return 0;
}