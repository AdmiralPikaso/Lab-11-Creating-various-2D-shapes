#if defined(_WIN32) && !defined(NOMINMAX)
#define NOMINMAX
#endif

#include <SFML/OpenGL.hpp>
#include <SFML/Window.hpp>

#include <algorithm>
#include <array>
#include <cmath>
#include <cstdio>
#include <cstddef>
#include <cstdlib>
#include <iostream>
#include <stdexcept>
#include <vector>

#ifdef _WIN32
#define LAB_GL_CALL APIENTRY
#else
#define LAB_GL_CALL
#endif

namespace
{
    // OpenGL 1.1 headers on Windows do not declare these newer enums.
    constexpr GLenum vertexShaderType = 0x8B31;   // GL_VERTEX_SHADER
    constexpr GLenum fragmentShaderType = 0x8B30; // GL_FRAGMENT_SHADER
    constexpr GLenum compileStatus = 0x8B81;      // GL_COMPILE_STATUS
    constexpr GLenum linkStatus = 0x8B82;         // GL_LINK_STATUS
    constexpr GLenum infoLogLength = 0x8B84;      // GL_INFO_LOG_LENGTH
    constexpr GLenum arrayBuffer = 0x8892;        // GL_ARRAY_BUFFER
    constexpr GLenum staticDraw = 0x88E4;         // GL_STATIC_DRAW

    constexpr char vertexSource[] = R"glsl(#version 330 core
in vec2 aPosition;
in vec3 aColor;
out vec3 vertexColor;

void main()
{
    vertexColor = aColor;
    gl_Position = vec4(aPosition, 0.0, 1.0);
}
)glsl";

    constexpr char fragmentSource[] = R"glsl(#version 330 core
in vec3 vertexColor;
out vec4 fragmentColor;
uniform bool useUniformColor;
uniform bool useVertexColor;
uniform vec4 fillColor;

void main()
{
    fragmentColor = vec4(0.0, 1.0, 0.0, 1.0);
    if (useUniformColor)
        fragmentColor = fillColor;
    else if (useVertexColor)
        fragmentColor = vec4(vertexColor, 1.0);
}
)glsl";

    using Color = std::array<GLfloat, 3>;

    struct Vertex
    {
        std::array<GLfloat, 2> position;
        Color color;
    };

    constexpr int fanSegments = 6;
    constexpr int pentagonSides = 5;
    constexpr GLfloat pi = 3.14159265358979323846f;
    constexpr std::array<GLsizei, 3> shapeVertexCounts = {
        2 * 3,                     // Quadrilateral
        fanSegments * 3,           // Fan
        (pentagonSides - 2) * 3,   // Pentagon
    };

    std::array<GLfloat, 2> pointOnCircle(GLfloat radius, GLfloat angle)
    {
        return { radius * std::cos(angle), radius * std::sin(angle) };
    }

    Color hsvToRgb(GLfloat hue)
    {
        hue -= std::floor(hue);
        const GLfloat h = hue * 6.0f;
        const GLfloat sector = std::floor(h);
        const GLfloat fraction = h - sector;
        const GLfloat q = 1.0f - fraction;
        const GLfloat t = fraction;
        switch (static_cast<int>(sector) % 6)
        {
        case 0: return { 1.0f, t, 0.0f };
        case 1: return { q, 1.0f, 0.0f };
        case 2: return { 0.0f, 1.0f, t };
        case 3: return { 0.0f, q, 1.0f };
        case 4: return { t, 0.0f, 1.0f };
        default: return { 1.0f, 0.0f, q };
        }
    }

    std::vector<Vertex> makeVertices()
    {
        constexpr Vertex bottomLeft{ { -0.70f, -0.55f },{ 1.0f, 0.15f, 0.15f } };
        constexpr Vertex bottomRight{ { 0.65f, -0.55f },{ 0.15f, 1.0f, 0.15f } };
        constexpr Vertex topRight{ { 0.48f, 0.52f },{ 0.15f, 0.35f, 1.0f } };
        constexpr Vertex topLeft{ { -0.55f, 0.65f },{ 1.0f, 0.9f, 0.1f } };
        std::vector<Vertex> vertices{
            bottomLeft, bottomRight, topRight,
            bottomLeft, topRight, topLeft,
        };

        constexpr std::array<GLfloat, 2> fanCenter{ 0.0f, -0.58f };
        constexpr Vertex fanCenterVertex{ { 0.0f, -0.58f },{ 1.0f, 1.0f, 1.0f } };
        constexpr GLfloat fanStartAngle = pi / 6.0f;
        constexpr GLfloat fanAngleStep = (2.0f * pi / 3.0f) / fanSegments;
        std::array<Vertex, fanSegments + 1> arc;
        for (int i = 0; i <= fanSegments; ++i)
        {
            const auto point = pointOnCircle(1.05f, fanStartAngle + i * fanAngleStep);
            arc[i] = { { point[0] + fanCenter[0], point[1] + fanCenter[1] },
                      hsvToRgb(static_cast<GLfloat>(i) / fanSegments) };
        }
        for (int i = 0; i < fanSegments; ++i)
            vertices.insert(vertices.end(), { fanCenterVertex, arc[i], arc[i + 1] });

        std::array<Vertex, pentagonSides> corners;
        for (int i = 0; i < pentagonSides; ++i)
        {
            const auto point = pointOnCircle(0.75f, pi / 2.0f + i * (2.0f * pi / pentagonSides));
            corners[i] = { { point[0], point[1] },
                          hsvToRgb(static_cast<GLfloat>(i) / pentagonSides) };
        }
        for (int i = 1; i < pentagonSides - 1; ++i)
            vertices.insert(vertices.end(), { corners[0], corners[i], corners[i + 1] });

        return vertices;
    }

    bool reportGlErrors(const char* operation) noexcept
    {
        bool failed = false;
        for (GLenum error = glGetError(); error != GL_NO_ERROR; error = glGetError())
        {
            std::fprintf(stderr, "%s: OpenGL error 0x%04X\n", operation, error);
            failed = true;
        }
        return failed;
    }

    void checkGl(const char* operation)
    {
        if (reportGlErrors(operation))
            throw std::runtime_error(operation);
    }

    template <typename Function>
    Function load(const char* name)
    {
        const auto address = sf::Context::getFunction(name);
        if (!address)
            throw std::runtime_error(name);
        return reinterpret_cast<Function>(address);
    }

#define LOAD_GL(name, result, parameters)                         \
    using name##Function = result (LAB_GL_CALL*) parameters;     \
    name##Function name = load<name##Function>(#name)

    struct OpenGlFunctions
    {
        LOAD_GL(glCreateShader, GLuint, (GLenum));
        LOAD_GL(glShaderSource, void, (GLuint, GLsizei, const char* const*, const GLint*));
        LOAD_GL(glCompileShader, void, (GLuint));
        LOAD_GL(glGetShaderiv, void, (GLuint, GLenum, GLint*));
        LOAD_GL(glGetShaderInfoLog, void, (GLuint, GLsizei, GLsizei*, char*));
        LOAD_GL(glDeleteShader, void, (GLuint));

        LOAD_GL(glCreateProgram, GLuint, ());
        LOAD_GL(glAttachShader, void, (GLuint, GLuint));
        LOAD_GL(glLinkProgram, void, (GLuint));
        LOAD_GL(glGetProgramiv, void, (GLuint, GLenum, GLint*));
        LOAD_GL(glGetProgramInfoLog, void, (GLuint, GLsizei, GLsizei*, char*));
        LOAD_GL(glUseProgram, void, (GLuint));
        LOAD_GL(glDeleteProgram, void, (GLuint));
        LOAD_GL(glGetAttribLocation, GLint, (GLuint, const char*));
        LOAD_GL(glGetUniformLocation, GLint, (GLuint, const char*));
        LOAD_GL(glUniform1i, void, (GLint, GLint));
        LOAD_GL(glUniform4f, void, (GLint, GLfloat, GLfloat, GLfloat, GLfloat));

        LOAD_GL(glGenVertexArrays, void, (GLsizei, GLuint*));
        LOAD_GL(glBindVertexArray, void, (GLuint));
        LOAD_GL(glDeleteVertexArrays, void, (GLsizei, const GLuint*));
        LOAD_GL(glGenBuffers, void, (GLsizei, GLuint*));
        LOAD_GL(glBindBuffer, void, (GLenum, GLuint));
        LOAD_GL(glBufferData, void, (GLenum, std::ptrdiff_t, const void*, GLenum));
        LOAD_GL(glDeleteBuffers, void, (GLsizei, const GLuint*));
        LOAD_GL(glEnableVertexAttribArray, void, (GLuint));
        LOAD_GL(glVertexAttribPointer, void, (GLuint, GLint, GLenum, GLboolean, GLsizei, const void*));
    };

#undef LOAD_GL
#undef LAB_GL_CALL

    struct SceneResources
    {
        const OpenGlFunctions& gl;
        GLuint vertexShader = 0;
        GLuint fragmentShader = 0;
        GLuint program = 0;
        GLuint vao = 0;
        GLuint vbo = 0;

        ~SceneResources()
        {
            if (vao)
            {
                gl.glDeleteVertexArrays(1, &vao);
                reportGlErrors("glDeleteVertexArrays");
            }
            if (vbo)
            {
                gl.glDeleteBuffers(1, &vbo);
                reportGlErrors("glDeleteBuffers");
            }
            if (program)
            {
                gl.glUseProgram(0);
                reportGlErrors("glUseProgram(0)");
                gl.glDeleteProgram(program);
                reportGlErrors("glDeleteProgram");
            }
            if (fragmentShader)
            {
                gl.glDeleteShader(fragmentShader);
                reportGlErrors("glDeleteShader(fragment)");
            }
            if (vertexShader)
            {
                gl.glDeleteShader(vertexShader);
                reportGlErrors("glDeleteShader(vertex)");
            }
        }
    };

    void compileShader(const OpenGlFunctions& gl, GLuint& shader, GLenum type,
        const char* source, const char* stage)
    {
        shader = gl.glCreateShader(type);
        checkGl("glCreateShader");
        if (!shader)
            throw std::runtime_error("glCreateShader returned 0");

        gl.glShaderSource(shader, 1, &source, nullptr);
        checkGl("glShaderSource");
        gl.glCompileShader(shader);
        checkGl("glCompileShader");

        GLint compiled = GL_FALSE;
        gl.glGetShaderiv(shader, compileStatus, &compiled);
        checkGl("glGetShaderiv(GL_COMPILE_STATUS)");
        GLint length = 0;
        gl.glGetShaderiv(shader, infoLogLength, &length);
        checkGl("glGetShaderiv(GL_INFO_LOG_LENGTH)");
        if (length > 1)
        {
            std::vector<char> log(length);
            gl.glGetShaderInfoLog(shader, length, nullptr, log.data());
            checkGl("glGetShaderInfoLog");
            std::cerr << stage << " shader: " << log.data() << '\n';
        }
        if (compiled != GL_TRUE)
            throw std::runtime_error(stage);
    }

    void initializeScene(SceneResources& scene)
    {
        const auto& gl = scene.gl;
        compileShader(gl, scene.vertexShader, vertexShaderType, vertexSource, "Vertex shader compilation");
        compileShader(gl, scene.fragmentShader, fragmentShaderType, fragmentSource, "Fragment shader compilation");

        scene.program = gl.glCreateProgram();
        checkGl("glCreateProgram");
        if (!scene.program)
            throw std::runtime_error("glCreateProgram returned 0");

        gl.glAttachShader(scene.program, scene.vertexShader);
        checkGl("glAttachShader(vertex)");
        gl.glAttachShader(scene.program, scene.fragmentShader);
        checkGl("glAttachShader(fragment)");
        gl.glLinkProgram(scene.program);
        checkGl("glLinkProgram");

        GLint linked = GL_FALSE;
        gl.glGetProgramiv(scene.program, linkStatus, &linked);
        checkGl("glGetProgramiv(GL_LINK_STATUS)");
        GLint length = 0;
        gl.glGetProgramiv(scene.program, infoLogLength, &length);
        checkGl("glGetProgramiv(GL_INFO_LOG_LENGTH)");
        if (length > 1)
        {
            std::vector<char> log(length);
            gl.glGetProgramInfoLog(scene.program, length, nullptr, log.data());
            checkGl("glGetProgramInfoLog");
            std::cerr << "Program link: " << log.data() << '\n';
        }
        if (linked != GL_TRUE)
            throw std::runtime_error("Shader program link failed");

        const GLint position = gl.glGetAttribLocation(scene.program, "aPosition");
        checkGl("glGetAttribLocation");
        if (position == -1)
            throw std::runtime_error("Shader attribute aPosition was not found");
        const GLint color = gl.glGetAttribLocation(scene.program, "aColor");
        checkGl("glGetAttribLocation");
        if (color == -1)
            throw std::runtime_error("Shader attribute aColor was not found");

        gl.glGenVertexArrays(1, &scene.vao);
        checkGl("glGenVertexArrays");
        gl.glBindVertexArray(scene.vao);
        checkGl("glBindVertexArray");
        gl.glGenBuffers(1, &scene.vbo);
        checkGl("glGenBuffers");
        gl.glBindBuffer(arrayBuffer, scene.vbo);
        checkGl("glBindBuffer");
        const auto vertices = makeVertices();
        gl.glBufferData(arrayBuffer, vertices.size() * sizeof(Vertex), vertices.data(), staticDraw);
        checkGl("glBufferData");

        const auto positionIndex = static_cast<GLuint>(position);
        gl.glEnableVertexAttribArray(positionIndex);
        checkGl("glEnableVertexAttribArray");
        gl.glVertexAttribPointer(positionIndex, 2, GL_FLOAT, GL_FALSE, sizeof(Vertex), nullptr);
        checkGl("glVertexAttribPointer");
        const auto colorIndex = static_cast<GLuint>(color);
        gl.glEnableVertexAttribArray(colorIndex);
        checkGl("glEnableVertexAttribArray");
        gl.glVertexAttribPointer(colorIndex, 3, GL_FLOAT, GL_FALSE, sizeof(Vertex),
            reinterpret_cast<const void*>(offsetof(Vertex, color)));
        checkGl("glVertexAttribPointer");
        gl.glBindBuffer(arrayBuffer, 0);
        checkGl("glBindBuffer(0)");
    }

    void drawShapes(sf::Vector2u size)
    {
        const auto width = static_cast<GLsizei>(size.x);
        const auto height = static_cast<GLsizei>(size.y);
        const auto shapeCount = static_cast<GLsizei>(shapeVertexCounts.size());
        const auto side = std::min(width / shapeCount, height);
        auto x = (width - side * shapeCount) / 2;
        const auto y = (height - side) / 2;

        GLint first = 0;
        for (const auto count : shapeVertexCounts)
        {
            glViewport(x, y, side, side);
            checkGl("glViewport");
            glDrawArrays(GL_TRIANGLES, first, count);
            checkGl("glDrawArrays");
            first += count;
            x += side;
        }
    }
} // namespace

int main()
{
    try
    {
        sf::ContextSettings settings;
        settings.majorVersion = 3;
        settings.minorVersion = 3;
        settings.attributeFlags = sf::ContextSettings::Core;
        sf::Window window(sf::VideoMode({ 960, 400 }), "Lab 11 - 2D Shapes",
            sf::Style::Default, sf::State::Windowed, settings);
        if (!window.isOpen() || !window.setActive())
            throw std::runtime_error("Could not activate the OpenGL window");

        const auto actual = window.getSettings();
        if (actual.majorVersion < 3 || (actual.majorVersion == 3 && actual.minorVersion < 3))
            throw std::runtime_error("OpenGL 3.3 or newer is required");
        window.setFramerateLimit(60);

        const OpenGlFunctions gl;
        SceneResources scene{ gl };
        initializeScene(scene);

        glClearColor(0.0f, 0.0f, 0.0f, 1.0f);
        checkGl("glClearColor");
        gl.glUseProgram(scene.program);
        checkGl("glUseProgram");

        const GLint colorMode = gl.glGetUniformLocation(scene.program, "useUniformColor");
        const GLint vertexColorMode = gl.glGetUniformLocation(scene.program, "useVertexColor");
        const GLint fillColor = gl.glGetUniformLocation(scene.program, "fillColor");
        checkGl("glGetUniformLocation");
        if (colorMode == -1 || vertexColorMode == -1 || fillColor == -1)
            throw std::runtime_error("Color uniforms were not found");
        gl.glUniform1i(colorMode, GL_FALSE);
        gl.glUniform1i(vertexColorMode, GL_FALSE);
        gl.glUniform4f(fillColor, 1.0f, 0.5f, 0.0f, 1.0f);
        checkGl("glUniform");

        // Keep the context alive until SceneResources releases its objects.
        while (true)
        {
            while (const auto event = window.pollEvent())
            {
                if (event->is<sf::Event::Closed>())
                    return EXIT_SUCCESS;
                if (const auto* key = event->getIf<sf::Event::KeyPressed>();
                    key && key->code == sf::Keyboard::Key::Escape)
                    return EXIT_SUCCESS;
                if (const auto* key = event->getIf<sf::Event::KeyPressed>();
                    key && (key->code == sf::Keyboard::Key::Num2 || key->code == sf::Keyboard::Key::Num3 ||
                        key->code == sf::Keyboard::Key::Num4))
                {
                    gl.glUniform1i(colorMode, key->code == sf::Keyboard::Key::Num3);
                    gl.glUniform1i(vertexColorMode, key->code == sf::Keyboard::Key::Num4);
                    checkGl("glUniform1i");
                }
            }

            glClear(GL_COLOR_BUFFER_BIT);
            checkGl("glClear");
            drawShapes(window.getSize());
            window.display();
        }
    }
    catch (const std::exception& error)
    {
        std::cerr << "Lab11Shapes: " << error.what() << '\n';
        return EXIT_FAILURE;
    }
}
