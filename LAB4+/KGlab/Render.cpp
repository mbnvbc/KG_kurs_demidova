#include "Render.h"
#include "GUItextRectangle.h"
#include "MyShaders.h"
#include "ObjLoader.h"
#include "Texture.h"

#include <windows.h>
#include <GL/gl.h>
#include <GL/glu.h>
#include <iomanip>
#include <iostream>
#include <sstream>
#include <cmath>
#include <vector>
#include <cstdlib>
#include <ctime>

#include "debout.h"

// Внутренняя логика "движка"
#include "MyOGL.h"
extern OpenGL gl;
#include "Light.h"
Light light;
#include "Camera.h"
Camera camera;

// ========== РЕЖИМЫ ОТОБРАЖЕНИЯ ==========
bool texturing = true;   // Текстуры вкл/выкл
bool lightning = true;   // Освещение вкл/выкл
bool alpha = false;      // Альфа-наложение вкл/выкл

// ========== ПАРАМЕТРЫ СОЛНЕЧНОЙ СИСТЕМЫ ==========
float timeScale = 1.0f;                    // Скорость времени (1.0 = нормальная)
bool isPaused = false;                     // Пауза
float planetSelfSpeedMultiplier = 1.0f;   // Множитель скорости вращения вокруг оси

// Структура планеты (и солнца)
struct Planet {
    char name[20];
    float orbitRadius;    // Радиус орбиты
    float speed;          // Скорость движения по орбите
    float size;           // Размер планеты
    float selfSpeed;      // Скорость вращения вокруг оси
    float angle;          // Текущий угол на орбите
    float selfAngle;      // Текущий угол вращения вокруг оси
    float r1, g1, b1;     // Цвет верхней половины
    float r2, g2, b2;     // Цвет нижней половины
    int hasRings;         // Есть ли кольца (1 = да, 0 = нет)
};

Planet planets[9];  // 8 планет + Солнце (индекс 8)

// ========== ОГНЕННЫЕ ШАРЫ (вылетают из солнца) ==========
struct FireBall {
    float x, y, z;      // Позиция
    float vx, vy, vz;   // Скорость
    float size;          // Размер
    float life;          // Оставшееся время жизни
    bool active;         // Активен ли
};
std::vector<FireBall> fireBalls;

// ========== РАКЕТА ==========
struct Rocket {
    float x, y, z;      // Позиция
    float angle;         // Угол поворота
    float progress;      // Прогресс полёта (0..1)
    bool active;         // Активна ли
};
Rocket rocket;
float rocketSpeed = 0.3f;  // Скорость ракеты

// ========== OBJ МОДЕЛЬ РАКЕТЫ ==========
ObjModel rocketModel;           // Модель ракеты из OBJ-файла
bool rocketModelLoaded = false; // Загружена ли модель
bool useObjModel = true;        // Использовать OBJ или кубическую ракету

// ========== ПРОТОТИПЫ ФУНКЦИЙ ==========
void drawSphere(float radius, float r, float g, float b);
void drawCube(float size);
void drawOrbit(float radius);
void drawRings(float planetSize);
void drawBackground();
void spawnFireBalls();
void updateFireBalls(double deltaTime);
void drawFireBalls();
void startRocket();
void updateRocket(double deltaTime);
void drawRocket();

// ========== ПЕРЕКЛЮЧЕНИЕ РЕЖИМОВ (L, T, A) ==========
void switchModes(OpenGL* sender, KeyEventArg arg)
{
    auto key = LOWORD(MapVirtualKeyA(arg.key, MAPVK_VK_TO_CHAR));

    switch (key)
    {
    case 'L': lightning = !lightning; break;  // Освещение
    case 'T': texturing = !texturing; break;  // Текстуры
    case 'A': alpha = !alpha; break;          // Альфа
    }
}

// ========== УПРАВЛЕНИЕ СОЛНЕЧНОЙ СИСТЕМОЙ ==========
void solarSystemControls(OpenGL* sender, KeyEventArg arg)
{
    auto key = LOWORD(MapVirtualKeyA(arg.key, MAPVK_VK_TO_CHAR));

    switch (key)
    {
    case ' ': isPaused = !isPaused; break;                    // Пауза
    case '+': timeScale = min(timeScale + 0.2f, 4.0f); break; // Ускорить время
    case '-': timeScale = max(timeScale - 0.2f, 0.1f); break; // Замедлить время
    case '0': timeScale = 1.0f; break;                        // Сброс скорости

    case 'R': case 'r':  // Сброс вращения всех планет
        for (int i = 0; i < 9; i++) {
            planets[i].angle = 0.0f;
            planets[i].selfAngle = 0.0f;
        }
        break;

    case 'P': case 'p':  // Увеличить скорость вращения вокруг оси
        planetSelfSpeedMultiplier = min(planetSelfSpeedMultiplier + 0.2f, 3.0f);
        break;
    case 'O': case 'o':  // Уменьшить скорость вращения вокруг оси
        planetSelfSpeedMultiplier = max(planetSelfSpeedMultiplier - 0.2f, 0.2f);
        break;

    case 'F': case 'f': spawnFireBalls(); break;  // Огненные шары
    case 'S': case 's': if (!rocket.active) startRocket(); break;  // Запуск ракеты
    case 'C': case 'c': light.SetPosition(0.0f, 0.0f, 0.0f); break;  // Свет в центр солнца
    case 'M': case 'm': useObjModel = !useObjModel; break;  // Переключение модели ракеты
    }
}

// ========== РИСОВАНИЕ СФЕРЫ ==========
void drawSphere(float radius, float r, float g, float b)
{
    glColor3f(r, g, b);
    GLUquadric* quad = gluNewQuadric();
    gluSphere(quad, radius, 50, 50);  // 50 сегментов по широте и долготе
    gluDeleteQuadric(quad);
}

// ========== РИСОВАНИЕ КУБА ==========
void drawCube(float size)
{
    float s = size / 2.0f;
    glBegin(GL_QUADS);
    // Передняя грань (Z+)
    glNormal3f(0, 0, 1);
    glVertex3f(-s, -s, s); glVertex3f(s, -s, s);
    glVertex3f(s, s, s);   glVertex3f(-s, s, s);
    // Задняя грань (Z-)
    glNormal3f(0, 0, -1);
    glVertex3f(-s, -s, -s); glVertex3f(-s, s, -s);
    glVertex3f(s, s, -s);   glVertex3f(s, -s, -s);
    // Верхняя грань (Y+)
    glNormal3f(0, 1, 0);
    glVertex3f(-s, s, -s); glVertex3f(-s, s, s);
    glVertex3f(s, s, s);   glVertex3f(s, s, -s);
    // Нижняя грань (Y-)
    glNormal3f(0, -1, 0);
    glVertex3f(-s, -s, -s); glVertex3f(s, -s, -s);
    glVertex3f(s, -s, s);   glVertex3f(-s, -s, s);
    // Правая грань (X+)
    glNormal3f(1, 0, 0);
    glVertex3f(s, -s, -s); glVertex3f(s, s, -s);
    glVertex3f(s, s, s);   glVertex3f(s, -s, s);
    // Левая грань (X-)
    glNormal3f(-1, 0, 0);
    glVertex3f(-s, -s, -s); glVertex3f(-s, -s, s);
    glVertex3f(-s, s, s);   glVertex3f(-s, s, -s);
    glEnd();
}

// ========== РИСОВАНИЕ ОРБИТЫ ==========
void drawOrbit(float radius)
{
    glDisable(GL_LIGHTING);           
    glColor3f(0.4f, 0.4f, 0.5f);     // Серо-синий цвет
    glBegin(GL_LINE_LOOP);
    for (int i = 0; i < 360; i += 10) {
        float rad = (float)i * 3.14159f / 180.0f;
        glVertex3f(cos(rad) * radius, sin(rad) * radius, 0.0f);
    }
    glEnd();
    if (lightning) glEnable(GL_LIGHTING);  // Восстанавливаем освещение
}

// ========== РИСОВАНИЕ КОЛЕЦ САТУРНА ==========
void drawRings(float planetSize)
{
    if (!lightning) {
        glDisable(GL_LIGHTING);
        glColor3f(0.8f, 0.7f, 0.5f);  // Цвет колец без освещения
    }

    glBegin(GL_QUAD_STRIP);
    for (int i = 0; i <= 360; i += 10) {
        float rad = (float)i * 3.14159f / 180.0f;
        float x1 = cos(rad) * (planetSize + 0.10f);  // Внутренний край
        float y1 = sin(rad) * (planetSize + 0.10f);
        float x2 = cos(rad) * (planetSize + 0.30f);  // Внешний край
        float y2 = sin(rad) * (planetSize + 0.30f);

        // Нормаль направлена от центра планеты (по радиусу)
        float nx = cos(rad);
        float ny = sin(rad);
        float length = sqrt(nx * nx + ny * ny);
        nx /= length;
        ny /= length;

        glNormal3f(nx, ny, 0.2f);   // Верхняя кромка
        glVertex3f(x1, y1, 0.05f);
        glNormal3f(nx, ny, -0.2f);  // Нижняя кромка
        glVertex3f(x2, y2, -0.05f);
    }
    glEnd();
}

// ========== ФОН (СИНИЙ ГРАДИЕНТ + ЗВЁЗДЫ) ==========
void drawBackground()
{
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);

    // Переключаемся на 2D-проекцию
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, (double)gl.getWidth(), 0, (double)gl.getHeight(), -1.0, 1.0);

    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    int w = gl.getWidth();
    int h = gl.getHeight();

    // Синий градиент (от тёмного сверху до фиолетового снизу)
    glBegin(GL_QUADS);
    glColor3f(0.05f, 0.05f, 0.15f);  // Верх
    glVertex2f(0, (float)h);
    glVertex2f((float)w, (float)h);
    glColor3f(0.15f, 0.10f, 0.25f);  // Низ
    glVertex2f((float)w, 0);
    glVertex2f(0, 0);
    glEnd();

    // 2000 мелких звёзд
    glPointSize(1.0f);
    glBegin(GL_POINTS);
    srand(42);  // Фиксированный seed для одинаковых звёзд
    for (int i = 0; i < 2000; i++) {
        float x = (float)(rand() % w);
        float y = (float)(rand() % h);
        float brightness = 0.4f + (float)(rand() % 100) / 100.0f * 0.6f;
        glColor3f(brightness, brightness, brightness);
        glVertex2f(x, y);
    }
    glEnd();

    // 100 крупных ярких звёзд
    glPointSize(2.0f);
    glBegin(GL_POINTS);
    for (int i = 0; i < 100; i++) {
        float x = (float)(rand() % w);
        float y = (float)(rand() % h);
        glColor3f(1.0f, 1.0f, 0.9f);
        glVertex2f(x, y);
    }
    glEnd();
    glPointSize(1.0f);

    // Восстанавливаем 3D-проекцию
    glPopMatrix();
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);

    glEnable(GL_DEPTH_TEST);
    if (lightning) glEnable(GL_LIGHTING);
}

// ========== ОГНЕННЫЕ ШАРЫ ==========

// Создание огненных шаров, вылетающих из центра (солнца)
void spawnFireBalls()
{
    srand((unsigned int)time(NULL));
    int count = 5 + (rand() % 6);  // От 5 до 10 шаров

    for (int b = 0; b < count; b++) {
        FireBall fb;
        fb.x = 0.0f; fb.y = 0.0f; fb.z = 0.0f;  // Из центра солнца

        // Случайное направление полёта
        float theta = (float)(rand() % 360) * 3.14159f / 180.0f;
        float phi = (float)((rand() % 180) - 90) * 3.14159f / 180.0f;

        float speed = 5.0f + (float)(rand() % 80) / 10.0f;
        fb.vx = cos(theta) * cos(phi) * speed;
        fb.vy = sin(theta) * cos(phi) * speed;
        fb.vz = sin(phi) * speed;

        fb.size = 0.06f + (float)(rand() % 50) / 500.0f;
        fb.life = 2.0f;    // Время жизни 2 секунды
        fb.active = true;

        fireBalls.push_back(fb);
    }
}

// Обновление позиций огненных шаров
void updateFireBalls(double deltaTime)
{
    float dt = (float)deltaTime;
    for (int i = 0; i < (int)fireBalls.size(); i++) {
        if (!fireBalls[i].active) continue;

        fireBalls[i].x += fireBalls[i].vx * dt;
        fireBalls[i].y += fireBalls[i].vy * dt;
        fireBalls[i].z += fireBalls[i].vz * dt;
        fireBalls[i].life -= dt;

        // Удаляем шары с истёкшим временем жизни
        if (fireBalls[i].life <= 0.0f) {
            fireBalls.erase(fireBalls.begin() + i);
            i--;
        }
    }
}

// Отрисовка огненных шаров
void drawFireBalls()
{
    glDisable(GL_LIGHTING);  
    for (const auto& fb : fireBalls) {
        float intensity = fb.life / 2.0f;  // Затухание
        glColor3f(1.0f, 0.5f + intensity * 0.5f, 0.2f * intensity);
        glPushMatrix();
        glTranslated(fb.x, fb.y, fb.z);
        GLUquadric* quad = gluNewQuadric();
        gluSphere(quad, fb.size, 10, 10);
        gluDeleteQuadric(quad);
        glPopMatrix();
    }
    if (lightning) glEnable(GL_LIGHTING);
}

// ========== РАКЕТА ==========

// Запуск ракеты (из центра системы к Сатурну)
void startRocket()
{
    rocket.active = true;
    rocket.progress = 0.0f;
    rocket.x = cos(0.0f) * 4.0f;   // Стартовая позиция
    rocket.y = sin(0.0f) * 4.0f;
    rocket.z = 0.5f;
    rocket.angle = 45.0f;
}

// Обновление позиции ракеты (летит по спирали к Сатурну)
void updateRocket(double deltaTime)
{
    if (!rocket.active) return;

    float dt = (float)deltaTime;
    rocket.progress += rocketSpeed * dt;

    if (rocket.progress >= 1.0f) {
        rocket.active = false;  // Долетела
        return;
    }

    float startRadius = 4.0f;    // От орбиты Юпитера
    float endRadius = 4.8f;      // К орбите Сатурна
    float radius = startRadius + (endRadius - startRadius) * rocket.progress;
    float angleRad = rocket.progress * 3.14159f * 2.0f;

    rocket.x = cos(angleRad) * radius;
    rocket.y = sin(angleRad) * radius;
    rocket.z = 0.3f + sin(rocket.progress * 3.14159f) * 0.5f;  // Небольшое покачивание
}

// Отрисовка ракеты
void drawRocket()
{
    if (!rocket.active) return;

    // Сохраняем текущий материал, чтобы восстановить после отрисовки
    float savedAmb[4], savedDif[4], savedSpec[4];
    float savedShininess;
    glGetMaterialfv(GL_FRONT, GL_AMBIENT, savedAmb);
    glGetMaterialfv(GL_FRONT, GL_DIFFUSE, savedDif);
    glGetMaterialfv(GL_FRONT, GL_SPECULAR, savedSpec);
    glGetMaterialfv(GL_FRONT, GL_SHININESS, &savedShininess);

    glPushMatrix();
    glTranslated(rocket.x, rocket.y, rocket.z);

    // Направляем ракету по касательной к орбите
    float angleRad = rocket.progress * 3.14159f * 2.0f;
    glRotated(angleRad * 57.3f + 90.0, 0.0, 0.0, 1.0);

    if (rocketModelLoaded && useObjModel) {
        // --- OBJ-модель ракеты ---
        glDisable(GL_LIGHTING);   
        glDisable(GL_TEXTURE_2D);

        glPushMatrix();
        glRotated(-90.0, 0.0, 1.0, 0.0);   
        glRotated(180.0, 1.0, 0.0, 0.0);     
        glScaled(0.003, 0.003, 0.003);       // Масштаб (очень маленькая)
        rocketModel.Draw();
        glPopMatrix();

        if (lightning) glEnable(GL_LIGHTING);
        if (texturing) glEnable(GL_TEXTURE_2D);
    }
    else {
        // --- Кубическая ракета ---
        glDisable(GL_LIGHTING);

        // Корпус (серый)
        glColor3f(0.8f, 0.8f, 0.8f);
        glPushMatrix();
        glScaled(0.4f, 0.1f, 0.1f);
        drawCube(1.0f);
        glPopMatrix();

        // Нос (красный)
        glColor3f(1.0f, 0.3f, 0.3f);
        glPushMatrix();
        glTranslated(0.25f, 0.0, 0.0);
        GLUquadric* quad = gluNewQuadric();
        gluSphere(quad, 0.1f, 10, 10);
        gluDeleteQuadric(quad);
        glPopMatrix();

        // Крылья (тёмно-серые)
        glColor3f(0.6f, 0.6f, 0.6f);
        glPushMatrix();
        glTranslated(-0.1f, 0.1f, 0.0);
        glScaled(0.15f, 0.04f, 0.04f);
        drawCube(1.0f);
        glPopMatrix();
        glPushMatrix();
        glTranslated(-0.1f, -0.1f, 0.0);
        glScaled(0.15f, 0.04f, 0.04f);
        drawCube(1.0f);
        glPopMatrix();

        // Огонь из сопла (оранжевый)
        glColor3f(1.0f, 0.5f, 0.0f);
        glPushMatrix();
        glTranslated(-0.25f, 0.0, 0.0);
        quad = gluNewQuadric();
        gluSphere(quad, 0.08f, 10, 10);
        gluDeleteQuadric(quad);
        glPopMatrix();

        if (lightning) glEnable(GL_LIGHTING);
    }

    glPopMatrix();

    // Восстанавливаем материал, который был до отрисовки ракеты
    glMaterialfv(GL_FRONT, GL_AMBIENT, savedAmb);
    glMaterialfv(GL_FRONT, GL_DIFFUSE, savedDif);
    glMaterialfv(GL_FRONT, GL_SPECULAR, savedSpec);
    glMaterialf(GL_FRONT, GL_SHININESS, savedShininess);
}

// ========== ИНИЦИАЛИЗАЦИЯ ПЛАНЕТ ==========
void initPlanets()
{
    // Меркурий (серый / тёмно-серый)
    planets[0].orbitRadius = 1.5f; planets[0].speed = 2.0f;
    planets[0].size = 0.10f; planets[0].selfSpeed = 1.6f;
    planets[0].r1 = 0.7f; planets[0].g1 = 0.7f; planets[0].b1 = 0.7f;
    planets[0].r2 = 0.4f; planets[0].g2 = 0.4f; planets[0].b2 = 0.4f;
    planets[0].hasRings = 0;

    // Венера (жёлтый / оранжевый)
    planets[1].orbitRadius = 2.0f; planets[1].speed = 1.4f;
    planets[1].size = 0.12f; planets[1].selfSpeed = 1.3f;
    planets[1].r1 = 0.9f; planets[1].g1 = 0.8f; planets[1].b1 = 0.5f;
    planets[1].r2 = 0.7f; planets[1].g2 = 0.6f; planets[1].b2 = 0.3f;
    planets[1].hasRings = 0;

    // Земля (голубой / синий)
    planets[2].orbitRadius = 2.6f; planets[2].speed = 1.1f;
    planets[2].size = 0.13f; planets[2].selfSpeed = 1.1f;
    planets[2].r1 = 0.3f; planets[2].g1 = 0.6f; planets[2].b1 = 0.9f;
    planets[2].r2 = 0.1f; planets[2].g2 = 0.3f; planets[2].b2 = 0.6f;
    planets[2].hasRings = 0;

    // Марс (красный / коричневый)
    planets[3].orbitRadius = 3.2f; planets[3].speed = 0.9f;
    planets[3].size = 0.11f; planets[3].selfSpeed = 0.9f;
    planets[3].r1 = 0.9f; planets[3].g1 = 0.4f; planets[3].b1 = 0.3f;
    planets[3].r2 = 0.6f; planets[3].g2 = 0.2f; planets[3].b2 = 0.1f;
    planets[3].hasRings = 0;

    // Юпитер (оранжевый / коричневый)
    planets[4].orbitRadius = 4.0f; planets[4].speed = 0.6f;
    planets[4].size = 0.24f; planets[4].selfSpeed = 0.8f;
    planets[4].r1 = 0.9f; planets[4].g1 = 0.7f; planets[4].b1 = 0.5f;
    planets[4].r2 = 0.7f; planets[4].g2 = 0.5f; planets[4].b2 = 0.3f;
    planets[4].hasRings = 0;

    // Сатурн (жёлтый / кремовый + кольца)
    planets[5].orbitRadius = 4.8f; planets[5].speed = 0.45f;
    planets[5].size = 0.20f; planets[5].selfSpeed = 0.65f;
    planets[5].r1 = 0.95f; planets[5].g1 = 0.85f; planets[5].b1 = 0.6f;
    planets[5].r2 = 0.8f; planets[5].g2 = 0.7f; planets[5].b2 = 0.4f;
    planets[5].hasRings = 1;  // <-- Есть кольца

    // Уран (голубой / бирюзовый)
    planets[6].orbitRadius = 5.5f; planets[6].speed = 0.35f;
    planets[6].size = 0.16f; planets[6].selfSpeed = 0.55f;
    planets[6].r1 = 0.5f; planets[6].g1 = 0.8f; planets[6].b1 = 0.9f;
    planets[6].r2 = 0.3f; planets[6].g2 = 0.6f; planets[6].b2 = 0.7f;
    planets[6].hasRings = 0;

    // Нептун (синий / тёмно-синий)
    planets[7].orbitRadius = 6.2f; planets[7].speed = 0.28f;
    planets[7].size = 0.15f; planets[7].selfSpeed = 0.5f;
    planets[7].r1 = 0.2f; planets[7].g1 = 0.4f; planets[7].b1 = 0.9f;
    planets[7].r2 = 0.1f; planets[7].g2 = 0.2f; planets[7].b2 = 0.6f;
    planets[7].hasRings = 0;

    // Солнце (жёлтое / жёлтое, в центре)
    planets[8].orbitRadius = 0.0f; planets[8].speed = 0.0f;  // Не движется
    planets[8].size = 0.55f; planets[8].selfSpeed = 0.3f;    // Медленно вращается
    planets[8].r1 = 1.0f; planets[8].g1 = 0.9f; planets[8].b1 = 0.2f;
    planets[8].r2 = 1.0f; planets[8].g2 = 0.9f; planets[8].b2 = 0.2f;
    planets[8].hasRings = 0;

    // Сброс углов
    for (int i = 0; i < 9; i++) {
        planets[i].angle = 0.0f;
        planets[i].selfAngle = 0.0f;
    }
}

GuiTextRectangle text;  // Объект для вывода текста на экран

// ========== ИНИЦИАЛИЗАЦИЯ (вызывается один раз) ==========
void initRender()
{
    initPlanets();

    glPixelStorei(GL_UNPACK_ALIGNMENT, 4);  // 4 байта на пиксель

    // Настройка камеры
    camera.caclulateCameraPos();
    camera.setPosition(0.0f, 0.0f, 18.0f);  // Смотрим вдоль оси Z

    // Привязка событий к камере
    gl.WheelEvent.reaction(&camera, &Camera::Zoom);
    gl.MouseMovieEvent.reaction(&camera, &Camera::MouseMovie);
    gl.MouseLeaveEvent.reaction(&camera, &Camera::MouseLeave);
    gl.MouseLdownEvent.reaction(&camera, &Camera::MouseStartDrag);
    gl.MouseLupEvent.reaction(&camera, &Camera::MouseStopDrag);

    // Привязка событий к свету
    gl.MouseMovieEvent.reaction(&light, &Light::MoveLight);
    gl.KeyDownEvent.reaction(&light, &Light::StartDrug);
    gl.KeyUpEvent.reaction(&light, &Light::StopDrug);

    // Привязка клавиш
    gl.KeyDownEvent.reaction(switchModes);
    gl.KeyDownEvent.reaction(solarSystemControls);

    light.SetPosition(3.0f, 3.0f, 5.0f);  // Начальная позиция света

    text.setSize(600, 500);  // Размер текстового поля

    // Загрузка OBJ-модели ракеты
    rocketModel.LoadModel("models//Rocket.obj");
    rocketModelLoaded = true;
    rocket.active = false;
}

float view_matrix[16];  // Матрица MODELVIEW
double full_time = 0.0; // Общее время с запуска

// ========== ГЛАВНАЯ ФУНКЦИЯ ОТРИСОВКИ (вызывается каждый кадр) ==========
void Render(double delta_time)
{
    full_time += delta_time;

    // Ограничение delta_time для избежания скачков
    if (delta_time > 0.05) delta_time = 0.05;

    // V - переместить свет в позицию камеры
    if (gl.isKeyPressed('V')) {
        light.SetPosition(camera.x(), camera.y(), camera.z());
    }

    // Обновление углов планет и солнца
    if (!isPaused) {
        for (int i = 0; i < 9; i++) {
            planets[i].angle += (float)(delta_time * planets[i].speed * timeScale);
            planets[i].selfAngle += (float)(delta_time * planets[i].selfSpeed * timeScale * planetSelfSpeedMultiplier);
        }
    }

    updateFireBalls(delta_time);
    updateRocket(delta_time);

    // Настройка камеры и света
    camera.SetUpCamera();
    glGetFloatv(GL_MODELVIEW_MATRIX, view_matrix);
    light.SetUpLight();

    // Фон (звёзды)
    drawBackground();
    gl.DrawAxes();  // Оси координат

    glEnable(GL_NORMALIZE);
    glDisable(GL_LIGHTING);
    glDisable(GL_TEXTURE_2D);
    glDisable(GL_BLEND);

    if (lightning) glEnable(GL_LIGHTING);
    if (texturing) glEnable(GL_TEXTURE_2D);
    if (alpha) {
        glEnable(GL_BLEND);
        glBlendFunc(GL_SRC_ALPHA, GL_ONE_MINUS_SRC_ALPHA);
    }

    // Настройка материала по умолчанию
    float amb[] = { 0.2f, 0.2f, 0.2f, 1.0f };
    float dif[] = { 0.8f, 0.8f, 0.8f, 1.0f };
    float spec[] = { 1.0f, 1.0f, 1.0f, 1.0f };
    float sh = 32.0f;

    glMaterialfv(GL_FRONT, GL_AMBIENT, amb);
    glMaterialfv(GL_FRONT, GL_DIFFUSE, dif);
    glMaterialfv(GL_FRONT, GL_SPECULAR, spec);
    glMaterialf(GL_FRONT, GL_SHININESS, sh);
    glShadeModel(GL_SMOOTH);  

    // --- ОТРИСОВКА ОРБИТ ---
    for (int i = 0; i < 8; i++) {  // Только для планет (не для солнца)
        drawOrbit(planets[i].orbitRadius);
    }

    // --- ОГНЕННЫЕ ШАРЫ ---
    drawFireBalls();

    // --- ПЛАНЕТЫ И СОЛНЦЕ ---
    for (int i = 0; i < 9; i++) {
        // Позиция на орбите (для солнца orbitRadius = 0, всегда в центре)
        float x = cos(planets[i].angle) * planets[i].orbitRadius;
        float y = sin(planets[i].angle) * planets[i].orbitRadius;

        glPushMatrix();
        glTranslated(x, y, 0.0);
        glRotated((double)(planets[i].selfAngle * 57.3f), 0.0, 0.0, 1.0);

        // Верхняя половина сферы (цвет r1,g1,b1)
        glPushMatrix();
        glRotated(90.0, 1.0, 0.0, 0.0);  // Поворот для разреза по экватору
        glEnable(GL_CLIP_PLANE0);
        double clip_plane_top[] = { 0.0, 0.0, 1.0, 0.0 };  // Отсечь всё ниже экватора
        glClipPlane(GL_CLIP_PLANE0, clip_plane_top);
        drawSphere(planets[i].size, planets[i].r1, planets[i].g1, planets[i].b1);
        glDisable(GL_CLIP_PLANE0);
        glPopMatrix();

        // Нижняя половина сферы (цвет r2,g2,b2)
        glPushMatrix();
        glRotated(90.0, 1.0, 0.0, 0.0);
        glEnable(GL_CLIP_PLANE0);
        double clip_plane_bottom[] = { 0.0, 0.0, -1.0, 0.0 };  // Отсечь всё выше экватора
        glClipPlane(GL_CLIP_PLANE0, clip_plane_bottom);
        drawSphere(planets[i].size, planets[i].r2, planets[i].g2, planets[i].b2);
        glDisable(GL_CLIP_PLANE0);
        glPopMatrix();

        // Кольца для Сатурна (индекс 5)
        if (planets[i].hasRings == 1) {
            drawRings(planets[i].size);
        }

        glPopMatrix();
    }

    // --- РАКЕТА ---
    drawRocket();

    // --- ИСТОЧНИК СВЕТА ---
    glDisable(GL_LIGHTING);
    glColor3f(1.0f, 1.0f, 0.6f);
    GLUquadric* quad = gluNewQuadric();
    glPushMatrix();
    glTranslated(light.x(), light.y(), light.z());
    gluSphere(quad, 0.12f, 10, 10);
    glPopMatrix();
    gluDeleteQuadric(quad);
    if (lightning) glEnable(GL_LIGHTING);

    // ========== ТЕКСТ МЕНЮ (2D) ==========
    glMatrixMode(GL_PROJECTION);
    glPushMatrix();
    glLoadIdentity();
    glOrtho(0, (double)gl.getWidth() - 1.0, 0, (double)gl.getHeight() - 1.0, 0.0, 1.0);
    glMatrixMode(GL_MODELVIEW);
    glPushMatrix();
    glLoadIdentity();

    // Отключаем 3D-эффекты для 2D-текста
    glDisable(GL_LIGHTING);
    glDisable(GL_DEPTH_TEST);
    glDisable(GL_TEXTURE_2D);

    // Белая подложка под текст (для читаемости)
    glColor3f(1.0f, 1.0f, 1.0f);
    glBegin(GL_QUADS);
    glVertex2f(5.0f, (float)(gl.getHeight() - 5));
    glVertex2f(400.0f, (float)(gl.getHeight() - 5));
    glVertex2f(400.0f, (float)(gl.getHeight() - 510));
    glVertex2f(5.0f, (float)(gl.getHeight() - 510));
    glEnd();

    // Формирование текста меню
    std::wstringstream ss;
    ss << std::fixed << std::setprecision(3)
        << L"=== СОЛНЕЧНАЯ СИСТЕМА ===\n"
        << L"═══════════════════════════════════════\n"
        << L"УПРАВЛЕНИЕ:\n"
        << L"  Пробел - пауза\n"
        << L"  + / - - ускорение/замедление времени\n"
        << L"  0 - сброс скорости\n"
        << L"  R - сброс вращения планет\n"
        << L"  P / O - увеличить/уменьшить скорость оси\n"
        << L"  F - огненные шары (5-10 шт.)\n"
        << L"  M - переключить модель ракеты (OBJ/куб)\n"
        << L"  S - запустить ракету\n\n"
        << L"РЕЖИМЫ:\n"
        << L"  T - " << (texturing ? L"[вкл]выкл" : L"вкл[выкл]") << L" текстур\n"
        << L"  L - " << (lightning ? L"[вкл]выкл" : L"вкл[выкл]") << L" освещение\n"
        << L"  A - " << (alpha ? L"[вкл]выкл" : L"вкл[выкл]") << L" альфа-наложение\n"
        << L"  M - модель ракеты: " << (useObjModel ? L"OBJ" : L"КУБ") << L"\n\n"
        << L"СВЕТ И КАМЕРА:\n"
        << L"  C - свет в центр солнца\n"
        << L"  V - переместить свет в позицию камеры\n"
        << L"  G - двигать свет по горизонтали\n"
        << L"  G+ЛКМ - двигать свет по вертикали\n"
        << L"  Координаты света: (" << std::setw(7) << light.x() << "," << std::setw(7) << light.y() << "," << std::setw(7) << light.z() << ")\n"
        << L"  Координаты камеры: (" << std::setw(7) << camera.x() << "," << std::setw(7) << camera.y() << "," << std::setw(7) << camera.z() << ")\n\n"
        << L"ПАРАМЕТРЫ:\n"
        << L"  Скорость времени: " << timeScale << L"x  " << (isPaused ? L"(ПАУЗА)" : L"(ИДЁТ)") << L"\n"
        << L"  Скорость оси: " << planetSelfSpeedMultiplier << L"x\n"
        << L"  delta_time: " << std::setprecision(5) << delta_time << L"\n"
        << L"  full_time: " << std::setprecision(2) << full_time;

    // Вывод текста
    text.setPosition(10, gl.getHeight() - 10 - 500);
    text.setText(ss.str().c_str());
    text.Draw();

    // Восстановление 3D-проекции
    glMatrixMode(GL_PROJECTION);
    glPopMatrix();
    glMatrixMode(GL_MODELVIEW);
    glPopMatrix();
}
