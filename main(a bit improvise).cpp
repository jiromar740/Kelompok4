
#include <glad/glad.h>
#include <GLFW/glfw3.h>

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <cmath>
#include <algorithm>

#include <glm/glm.hpp>
#include <glm/gtc/matrix_transform.hpp>
#include <glm/gtc/type_ptr.hpp>

#define STB_IMAGE_IMPLEMENTATION
#include "stb_image.h"

const char* CABIN_TEX  = "textures/texture_kayu.jpg";
const char* FLOOR_TEX  = "textures/texture_rumput.jpg";

// WINDOW
const unsigned int SCR_WIDTH = 800;
const unsigned int SCR_HEIGHT = 600;

// CAMERA
glm::vec3 cameraPos = glm::vec3(0.0f, 0.0f, 3.0f);
glm::vec3 cameraFront = glm::vec3(0.0f, 0.0f, -1.0f);
glm::vec3 cameraUp = glm::vec3(0.0f, 1.0f, 0.0f);

float yaw = -90.0f;
float pitch = 0.0f;
float fov = 45.0f;

float lastX = 400.0f;
float lastY = 300.0f;
bool firstMouse = true;

float deltaTime = 0.0f;
float lastFrame = 0.0f;

// WINDOW CALLBACK
void framebuffer_size_callback(GLFWwindow* window, int width, int height) {
    glViewport(0, 0, width, height);
}

// MOUSE CALLBACK
void mouse_callback(GLFWwindow* window, double xpos, double ypos) {

    if (firstMouse) {
        lastX = (float)xpos;
        lastY = (float)ypos;
        firstMouse = false;
    }

    float xOffset = (float)xpos - lastX;
    float yOffset = lastY - (float)ypos;

    lastX = (float)xpos;
    lastY = (float)ypos;

    float sensitivity = 0.1f;

    xOffset *= sensitivity;
    yOffset *= sensitivity;

    yaw += xOffset;
    pitch += yOffset;

    pitch = glm::clamp(pitch, -89.0f, 89.0f);

    glm::vec3 direction;

    direction.x = cos(glm::radians(yaw)) * cos(glm::radians(pitch));
    direction.y = sin(glm::radians(pitch));
    direction.z = sin(glm::radians(yaw)) * cos(glm::radians(pitch));

    cameraFront = glm::normalize(direction);
}

// SCROLL CALLBACK
void scroll_callback(GLFWwindow* window, double xoffset, double yoffset) {
    fov -= (float)yoffset;
    fov = glm::clamp(fov, 20.0f, 70.0f);
}

// KEYBOARD INPUT
void processInput(GLFWwindow* window) {

    if (glfwGetKey(window, GLFW_KEY_ESCAPE) == GLFW_PRESS)
        glfwSetWindowShouldClose(window, true);

    float speed = 2.5f * deltaTime;

    if (glfwGetKey(window, GLFW_KEY_W) == GLFW_PRESS)
        cameraPos += speed * cameraFront;

    if (glfwGetKey(window, GLFW_KEY_S) == GLFW_PRESS)
        cameraPos -= speed * cameraFront;

    glm::vec3 right = glm::normalize(
        glm::cross(cameraFront, cameraUp)
    );

    if (glfwGetKey(window, GLFW_KEY_A) == GLFW_PRESS)
        cameraPos -= right * speed;

    if (glfwGetKey(window, GLFW_KEY_D) == GLFW_PRESS)
        cameraPos += right * speed;
}

// LOAD OBJ
std::vector<float> loadOBJ(const std::string& path) {

    std::ifstream file(path);

    if (!file.is_open()) {
        std::cout << "Failed to open OBJ!" << path << std::endl;
        return {};
    }

    std::vector<glm::vec3> positions;
    std::vector<glm::vec2> texcoords;

    struct FaceVertex { int v; int vt; };
    std::vector<FaceVertex> tris;

    std::string line;

    while (std::getline(file, line)) {

        std::stringstream ss(line);

        std::string prefix;
        ss >> prefix;

        if (prefix == "v") {

            glm::vec3 position;
            ss >> position.x >> position.y >> position.z;

            positions.push_back(position);
        }

        else if (prefix == "vt") {
            glm::vec2 t;
            ss >> t.x >> t.y;
            texcoords.push_back(t);
        }

        else if (prefix == "f") {

            std::vector<FaceVertex> face;
            std::string vertexData;

            while (ss >> vertexData) {

                std::vector<std::string> parts;
                std::stringstream token(vertexData);
                std::string part;
                while (std::getline(token, part, '/'))
                    parts.push_back(part);

                if (parts.empty() || parts[0].empty()) continue;

                FaceVertex fv;
                int vi = std::stoi(parts[0]);
                fv.v = (vi < 0) ? (int)positions.size() + vi : vi - 1;

                fv.vt = -1;
                if (parts.size() > 1 && !parts[1].empty()) {
                    int ti = std::stoi(parts[1]);
                    fv.vt = (ti < 0) ? (int)texcoords.size() + ti : ti - 1;
                }
                face.push_back(fv);
            }

            for (size_t i = 1; i + 1 < face.size(); i++) {
                tris.push_back(face[0]);
                tris.push_back(face[1]);
                tris.push_back(face[i + 1]);
            }
        }
    }
    file.close();

    if (positions.empty() || tris.empty()) {
        std::cout << "OBJ has no usable geometry!" << std::endl;
        return {};
    }
    if (texcoords.empty())
        std::cout << "WARNING: OBJ dont have UV (vt), texture wont show properly!" << std::endl;
    

    // FIND MODEL BOUNDS
    glm::vec3 minBound = positions[0];
    glm::vec3 maxBound = positions[0];

    for (const auto& p : positions) {
        minBound = glm::min(minBound, p);
        maxBound = glm::max(maxBound, p);
    }

    // CENTER AND SCALE MODEL
    glm::vec3 center = (minBound + maxBound) * 0.5f;
    glm::vec3 size = maxBound - minBound;

    float maxSize = std::max(size.x, std::max(size.y, size.z));

    if (maxSize <= 0.0f) {
        std::cout << "Invalid model dimensions!" << std::endl;
        return {};
    }

    float scale = 2.0f / maxSize;

    std::vector<float> vertices;

    // CONVERT TO TRIANGLES + CALCULATE NORMALS
    for (size_t i = 0; i + 2 < tris.size(); i += 3) {

        glm::vec3 a = (positions[tris[i].v] - center) * scale;
        glm::vec3 b = (positions[tris[i + 1].v] - center) * scale;
        glm::vec3 c = (positions[tris[i + 2].v] - center) * scale;

        glm::vec3 normal = glm::cross(b - a, c - a);

        if (glm::length(normal) < 0.000001f)
            continue;

        normal = glm::normalize(normal);

        glm::vec3 pts[3] = { a, b, c };

        for (int k = 0; k < 3; k++) {

            glm::vec2 uv(0.0f);
            int ti = tris[i + k].vt;
            if (ti >= 0 && ti < (int)texcoords.size()) uv = texcoords[ti];

            vertices.insert(vertices.end(), {
                pts[k].x, pts[k].y, pts[k].z,
                normal.x, normal.y, normal.z,
                uv.x, uv.y
            });
        }
    }

    std::cout << "OBJ loaded!" << path << " | Triangles: " << vertices.size() / 24 << std::endl;

    return vertices;
}

// MESH
struct Mesh {
    unsigned int VAO = 0, VBO = 0;
    int vertexCount = 0;
};

Mesh createMesh(const std::vector<float>& v) {

    Mesh m;
    if (v.empty()) return m;

    m.vertexCount = (int)(v.size() / 8);

    glGenVertexArrays(1, &m.VAO);
    glGenBuffers(1, &m.VBO);

    glBindVertexArray(m.VAO);
    glBindBuffer(GL_ARRAY_BUFFER, m.VBO);
    glBufferData(GL_ARRAY_BUFFER, v.size() * sizeof(float), v.data(), GL_STATIC_DRAW);

    // POSITION
    glVertexAttribPointer(0, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)0);
    glEnableVertexAttribArray(0);

    // NORMAL
    glVertexAttribPointer(1, 3, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(3 * sizeof(float)));
    glEnableVertexAttribArray(1);

    // TEXCOORD
    glVertexAttribPointer(2, 2, GL_FLOAT, GL_FALSE, 8 * sizeof(float), (void*)(6 * sizeof(float)));
    glEnableVertexAttribArray(2);

    return m;
}

std::vector<float> makeFloor(float half, float tile) {
    return {
        // pos                  // normal    // uv
        -half, 0.0f,  half,     0, 1, 0,     0.0f, 0.0f,
         half, 0.0f,  half,     0, 1, 0,     tile, 0.0f,
         half, 0.0f, -half,     0, 1, 0,     tile, tile,

        -half, 0.0f,  half,     0, 1, 0,     0.0f, 0.0f,
         half, 0.0f, -half,     0, 1, 0,     tile, tile,
        -half, 0.0f, -half,     0, 1, 0,     0.0f, tile
    };
}

// TEXTURE
unsigned int loadTexture(const char* path) {

    unsigned int tex;
    glGenTextures(1, &tex);
    glBindTexture(GL_TEXTURE_2D, tex);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_S, GL_REPEAT);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_WRAP_T, GL_REPEAT);

    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MIN_FILTER, GL_LINEAR_MIPMAP_LINEAR);
    glTexParameteri(GL_TEXTURE_2D, GL_TEXTURE_MAG_FILTER, GL_LINEAR);

    stbi_set_flip_vertically_on_load(true);

    int w, h, ch;
    unsigned char* data = stbi_load(path, &w, &h, &ch, 0);

    glPixelStorei(GL_UNPACK_ALIGNMENT, 1);

    if (data) {
        GLenum format = (ch == 1) ? GL_RED : (ch == 3) ? GL_RGB : GL_RGBA;
        glTexImage2D(GL_TEXTURE_2D, 0, format, w, h, 0, format, GL_UNSIGNED_BYTE, data);
    }
    else {
        std::cout << "Failed to load texture: " << path
                  << " (" << stbi_failure_reason() << ")" << std::endl;

        unsigned char magenta[3] = { 255, 0, 255 };
        glTexImage2D(GL_TEXTURE_2D, 0, GL_RGB, 1, 1, 0, GL_RGB, GL_UNSIGNED_BYTE, magenta);
    }

    glGenerateMipmap(GL_TEXTURE_2D);
    stbi_image_free(data);

    return tex;
}

// DRAW HELPER
void drawMesh(const Mesh& mesh, unsigned int tex, unsigned int shader, const glm::mat4& model) {

    glUniformMatrix4fv(
        glGetUniformLocation(shader, "model"),
        1, GL_FALSE, glm::value_ptr(model)
    );

    glActiveTexture(GL_TEXTURE0);
    glBindTexture(GL_TEXTURE_2D, tex);

    glBindVertexArray(mesh.VAO);
    glDrawArrays(GL_TRIANGLES, 0, mesh.vertexCount);
}

// SHADER
unsigned int createShaderProgram() {

    const char* vertexShaderSource = R"(
        #version 330 core

        layout (location = 0) in vec3 aPos;
        layout (location = 1) in vec3 aNormal;

        out vec3 FragPos;
        out vec3 Normal;

        uniform mat4 model;
        uniform mat4 view;
        uniform mat4 projection;

        void main() {

            FragPos = vec3(model * vec4(aPos, 1.0));

            Normal = mat3(transpose(inverse(model))) * aNormal;

            gl_Position = projection * view * model * vec4(aPos, 1.0);
        }
    )";

    const char* fragmentShaderSource = R"(
        #version 330 core

        in vec3 FragPos;
        in vec3 Normal;

        out vec4 FragColor;

        uniform vec3 lightPos;
        uniform vec3 viewPos;

        void main() {

            // AMBIENT
            float ambientStrength = 0.25;
            vec3 ambient = ambientStrength * vec3(1.0, 0.75, 0.45);

            // DIFFUSE
            vec3 norm = normalize(Normal);
            vec3 lightDir = normalize(lightPos - FragPos);

            float diff = max(dot(norm, lightDir), 0.0);
            vec3 diffuse = diff * vec3(1.0, 0.65, 0.25);

            // SPECULAR
            vec3 viewDir = normalize(viewPos - FragPos);
            vec3 reflectDir = reflect(-lightDir, norm);

            float spec = pow(max(dot(viewDir, reflectDir), 0.0), 32.0);
            vec3 specular = 0.5 * spec * vec3(1.0);

            vec3 result = ambient + diffuse + specular;

            FragColor = vec4(result, 1.0);
        }
    )";

    unsigned int vertexShader = glCreateShader(GL_VERTEX_SHADER);
    glShaderSource(vertexShader, 1, &vertexShaderSource, NULL);
    glCompileShader(vertexShader);

    unsigned int fragmentShader = glCreateShader(GL_FRAGMENT_SHADER);
    glShaderSource(fragmentShader, 1, &fragmentShaderSource, NULL);
    glCompileShader(fragmentShader);

    unsigned int shaderProgram = glCreateProgram();

    glAttachShader(shaderProgram, vertexShader);
    glAttachShader(shaderProgram, fragmentShader);
    glLinkProgram(shaderProgram);

    glDeleteShader(vertexShader);
    glDeleteShader(fragmentShader);

    return shaderProgram;
}

int main() {

    // INITIALIZE GLFW
    if (!glfwInit()) {
        std::cout << "Could not initialize GLFW!" << std::endl;
        return 1;
    }

    glfwWindowHint(GLFW_CONTEXT_VERSION_MAJOR, 3);
    glfwWindowHint(GLFW_CONTEXT_VERSION_MINOR, 3);
    glfwWindowHint(GLFW_OPENGL_PROFILE, GLFW_OPENGL_CORE_PROFILE);

    GLFWwindow* window = glfwCreateWindow(
        SCR_WIDTH, SCR_HEIGHT, "Kincir Ria - Kelompok 4", NULL, NULL
    );

    if (window == NULL) {
        glfwTerminate();
        return 1;
    }

    glfwMakeContextCurrent(window);

    if (!gladLoadGLLoader((GLADloadproc)glfwGetProcAddress)) {
        std::cout << "Failed to initialize GLAD!" << std::endl;
        glfwTerminate();
        return 1;
    }

    glViewport(0, 0, SCR_WIDTH, SCR_HEIGHT);

    glfwSetFramebufferSizeCallback(window, framebuffer_size_callback);
    glfwSetCursorPosCallback(window, mouse_callback);
    glfwSetScrollCallback(window, scroll_callback);
    glfwSetInputMode(window, GLFW_CURSOR, GLFW_CURSOR_DISABLED);

    // DEPTH TEST
    glEnable(GL_DEPTH_TEST);

    // LOAD MODEL
    Mesh wheelMesh = createMesh(loadOBJ(WHEEL_OBJ));

    if (wheelMesh.vertexCount == 0) {
        glfwTerminate();
        return 1;
    }

    Mesh cabinMesh = createMesh(loadOBJ(CABIN_OBJ));
    if (cabinMesh.vertexCount == 0)
        std::cout << "Kabin tidak dimuat, kabin dilewati." << std::endl;

    Mesh floorMesh = createMesh(makeFloor(15.0f, 15.0f));

    unsigned int shaderProgram = createShaderProgram();

    // LOAD TEXTURE
    unsigned int wheelTex = loadTexture(WHEEL_TEX);
    unsigned int cabinTex = loadTexture(CABIN_TEX);
    unsigned int floorTex = loadTexture(FLOOR_TEX);

    glUseProgram(shaderProgram);
    glUniform1i(glGetUniformLocation(shaderProgram, "texture1"), 0);

    // CREATE VAO AND VBO
    unsigned int VAO, VBO;

    glGenVertexArrays(1, &VAO);
    glGenBuffers(1, &VBO);

    glBindVertexArray(VAO);

    glBindBuffer(GL_ARRAY_BUFFER, VBO);

    glBufferData(
        GL_ARRAY_BUFFER,
        vertices.size() * sizeof(float),
        vertices.data(),
        GL_STATIC_DRAW
    );

    // POSITION ATTRIBUTE
    glVertexAttribPointer(
        0, 3, GL_FLOAT, GL_FALSE,
        6 * sizeof(float), (void*)0
    );
    glEnableVertexAttribArray(0);

    // NORMAL ATTRIBUTE
    glVertexAttribPointer(
        1, 3, GL_FLOAT, GL_FALSE,
        6 * sizeof(float), (void*)(3 * sizeof(float))
    );
    glEnableVertexAttribArray(1);

    unsigned int shaderProgram = createShaderProgram();

    // RENDER LOOP
    while (!glfwWindowShouldClose(window)) {

        float currentFrame = (float)glfwGetTime();
        deltaTime = currentFrame - lastFrame;
        lastFrame = currentFrame;

        deltaTime = std::min(deltaTime, 0.05f);

        processInput(window);

        wheelAngle += WHEEL_SPEED * deltaTime;
        if (wheelAngle >= 360.0f) wheelAngle -= 360.0f;

        glClearColor(0.025f, 0.035f, 0.075f, 1.0f);
        glClear(GL_COLOR_BUFFER_BIT | GL_DEPTH_BUFFER_BIT);

        glUseProgram(shaderProgram);

        glm::mat4 view = glm::lookAt(
            cameraPos,
            cameraPos + cameraFront,
            cameraUp
        );

        glm::mat4 projection = glm::perspective(
            glm::radians(fov),
            (float)SCR_WIDTH / (float)SCR_HEIGHT,
            0.1f,
            100.0f
        );

        glUniformMatrix4fv(
            glGetUniformLocation(shaderProgram, "view"),
            1, GL_FALSE, glm::value_ptr(view)
        );

        glUniformMatrix4fv(
            glGetUniformLocation(shaderProgram, "projection"),
            1, GL_FALSE, glm::value_ptr(projection)
        );

        glUniformMatrix4fv(
            glGetUniformLocation(shaderProgram, "lightPos"),
            5.0f, 10.0f, 8.0f
        );

        glUniform3fv(
            glGetUniformLocation(shaderProgram, "viewPos"),
            1, glm::value_ptr(cameraPos)
        );

        // SCENE
        glm::vec3 wheelCenter(0.0f, 4.0f, 0.0f);
        float wheelScale = 3.0f;
        float cabinScale = 0.4f;
        float rimRadius  = wheelScale * 0.9f;

        drawMesh(floorMesh, floorTex, shaderProgram, glm::mat4(1.0f));

        glm::mat4 base = glm::translate(glm::mat4(1.0f), wheelCenter);

        glm::mat4 wheelModel = base
            * glm::rotate(glm::mat4(1.0f), glm::radians(wheelAngle), glm::vec3(0, 0, 1))
            * glm::scale(glm::mat4(1.0f), glm::vec3(wheelScale));
        drawMesh(wheelMesh, wheelTex, shaderProgram, wheelModel);

        if (cabinMesh.vertexCount > 0) {
            for (int i = 0; i < CABIN_COUNT; i++) {

                float offset = i * (360.0f / CABIN_COUNT);

                glm::mat4 cabinModel = base
                    * glm::rotate(glm::mat4(1.0f), glm::radians(wheelAngle + offset), glm::vec3(0, 0, 1))
                    * glm::translate(glm::mat4(1.0f), glm::vec3(rimRadius, 0.0f, 0.0f))
                    * glm::rotate(glm::mat4(1.0f), glm::radians(-(wheelAngle + offset)), glm::vec3(0, 0, 1))
                    * glm::translate(glm::mat4(1.0f), glm::vec3(0.0f, -cabinScale, 0.0f))
                    * glm::scale(glm::mat4(1.0f), glm::vec3(cabinScale));

                drawMesh(cabinMesh, cabinTex, shaderProgram, cabinModel);
            }
        }

        glBindVertexArray(VAO);

        glDrawArrays(
            GL_TRIANGLES,
            0,
            (GLsizei)(vertices.size() / 6)
        );

        glfwSwapBuffers(window);
        glfwPollEvents();
    }

    Mesh meshes[] = { wheelMesh, cabinMesh, floorMesh };
    for (const Mesh& m : meshes) {
        if (m.VAO) glDeleteVertexArrays(1, &m.VAO);
        if (m.VBO) glDeleteBuffers(1, &m.VBO);
    }
    glDeleteTextures(1, &wheelTex);
    glDeleteTextures(1, &cabinTex);
    glDeleteTextures(1, &floorTex);
    glDeleteProgram(shaderProgram);

    glfwTerminate();

    return 0;
}