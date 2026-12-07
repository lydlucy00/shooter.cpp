#include "raylib.h"
#include "raymath.h"
#include <vector>
#include <cstdlib>
#include <ctime>
#include <cmath>
#include <algorithm>

struct Personaje {
    Vector3 posicion;
    Vector3 velocidad;
    float radio;
    float altura;
    Vector2 direccion;
    float velocidadPaseo;
    float velocidadPersecucion;
    float tiempoCambioDir;
    float cooldownAtaque;
    bool persiguiendo;
    bool activo;
    float tiempoRespawn;
    float faseAnimacion;
};

struct Nube {
    Vector3 posicion;
    float escala;
    float velocidad;
};

struct BloqueMapa {
    Vector3 centro;
    Vector3 tamano;
    Color color;
    bool esPlataformaParkour;
    bool esPerimetroGuerra;
};

struct Escombro {
    Vector3 posicion;
    Vector3 tamano;
    Color color;
};

struct ParticulaHumo {
    Vector3 origen;
    Vector3 posicion;
    float radioBase;
    float velocidadSubida;
    float derivaX;
    float derivaZ;
    float fase;
    float progreso;
};

struct Checkpoint {
    Vector3 posicion;
    float radioActivacion;
    bool activado;
    int puntosGuardados;
};

struct MotorFisicas {
    float gravedad = 24.0f;
    float fuerzaSalto = 9.4f;
    float alturaOjos = 1.8f;
    float amortiguacionImpulso = 8.0f;

    static bool CirculoChocaCajaXZ(float cx, float cz, float radio, const Vector3& centroCaja, const Vector3& tamCaja) {
        float minX = centroCaja.x - tamCaja.x * 0.5f;
        float maxX = centroCaja.x + tamCaja.x * 0.5f;
        float minZ = centroCaja.z - tamCaja.z * 0.5f;
        float maxZ = centroCaja.z + tamCaja.z * 0.5f;

        float closestX = Clamp(cx, minX, maxX);
        float closestZ = Clamp(cz, minZ, maxZ);

        float dx = cx - closestX;
        float dz = cz - closestZ;
        return (dx * dx + dz * dz) < (radio * radio);
    }

    bool MoverEnXZ(float& x, float& z, float baseY, float dx, float dz, float radio,
                   float limiteX, float limiteZ, const std::vector<BloqueMapa>& bloques, bool* choco = nullptr) const {
        if (choco) *choco = false;
        bool huboColision = false;

        auto bloqueaEnAltura = [&](const BloqueMapa& b) {
            float topBloque = b.centro.y + b.tamano.y * 0.5f;
            float botBloque = b.centro.y - b.tamano.y * 0.5f;
            if (baseY >= topBloque - 0.18f) return false;
            return (botBloque < baseY + 1.6f);
        };

        float nextX = Clamp(x + dx, -limiteX, limiteX);
        if (nextX != x + dx) {
            huboColision = true;
            if (choco) *choco = true;
        }

        bool colX = false;
        for (const auto& b : bloques) {
            if (!bloqueaEnAltura(b)) continue;
            if (CirculoChocaCajaXZ(nextX, z, radio, b.centro, b.tamano)) {
                colX = true;
                break;
            }
        }

        if (!colX) {
            x = nextX;
        } else {
            huboColision = true;
            if (choco) *choco = true;
        }

        float nextZ = Clamp(z + dz, -limiteZ, limiteZ);
        if (nextZ != z + dz) {
            huboColision = true;
            if (choco) *choco = true;
        }

        bool colZ = false;
        for (const auto& b : bloques) {
            if (!bloqueaEnAltura(b)) continue;
            if (CirculoChocaCajaXZ(x, nextZ, radio, b.centro, b.tamano)) {
                colZ = true;
                break;
            }
        }

        if (!colZ) {
            z = nextZ;
        } else {
            huboColision = true;
            if (choco) *choco = true;
        }

        return huboColision;
    }

    void ActualizarVertical(float& baseY, float& velY, bool& enSuelo, float x, float z, float radio, float dt,
                            const std::vector<BloqueMapa>& bloques) const {
        velY -= gravedad * dt;
        float nuevaBaseY = baseY + velY * dt;
        float sueloActual = 0.0f;

        for (const auto& b : bloques) {
            float topBloque = b.centro.y + b.tamano.y * 0.5f;
            if (CirculoChocaCajaXZ(x, z, radio * 0.85f, b.centro, b.tamano)) {
                if (baseY >= topBloque - 0.30f && topBloque > sueloActual) {
                    sueloActual = topBloque;
                }
            }
        }

        if (nuevaBaseY <= sueloActual) {
            nuevaBaseY = sueloActual;
            velY = 0.0f;
            enSuelo = true;
        } else {
            enSuelo = false;
        }

        baseY = nuevaBaseY;
    }

    void ResolverColisionPersonajes(std::vector<Personaje>& personajes, float limiteX, float limiteZ,
                                      const std::vector<BloqueMapa>& bloques) const {
        for (size_t i = 0; i < personajes.size(); i++) {
            if (!personajes[i].activo) continue;
            for (size_t j = i + 1; j < personajes.size(); j++) {
                if (!personajes[j].activo) continue;

                float dx = personajes[j].posicion.x - personajes[i].posicion.x;
                float dz = personajes[j].posicion.z - personajes[i].posicion.z;
                float distSq = dx * dx + dz * dz;
                float minDist = personajes[i].radio + personajes[j].radio;

                if (distSq < minDist * minDist) {
                    float dist = std::sqrt(distSq);
                    float nx = (dist > 0.0001f) ? (dx / dist) : 1.0f;
                    float nz = (dist > 0.0001f) ? (dz / dist) : 0.0f;
                    float overlap = (minDist - dist) * 0.5f;

                    MoverEnXZ(personajes[i].posicion.x, personajes[i].posicion.z, personajes[i].posicion.y,
                              -nx * overlap, -nz * overlap, personajes[i].radio,
                              limiteX - 1.5f, limiteZ - 1.5f, bloques);
                    MoverEnXZ(personajes[j].posicion.x, personajes[j].posicion.z, personajes[j].posicion.y,
                              nx * overlap, nz * overlap, personajes[j].radio,
                              limiteX - 1.5f, limiteZ - 1.5f, bloques);
                }
            }
        }
    }
};

struct EdificioBorde {
    float x, z, w, h, d;
    Color muro, techo;
    bool tieneHumo;
};

static Vector2 DireccionAleatoria() {
    float angulo = static_cast<float>(std::rand() % 360) * DEG2RAD;
    return { std::cos(angulo), std::sin(angulo) };
}

static std::vector<EdificioBorde> ObtenerEdificiosBorde(float limiteX, float limiteZ) {
    Color murallaGuerra = { 62, 65, 70, 255 };
    Color casaRuinaClaro = { 158, 148, 132, 255 };
    Color casaRuinaOscuro = { 112, 104, 96, 255 };
    Color tejadoDanado = { 122, 56, 44, 255 };

    float bx = limiteX + 1.2f;
    float bz = limiteZ + 1.2f;

    return {
        { -24.0f, -bz - 1.5f, 9.0f, 5.8f, 7.0f, casaRuinaClaro, tejadoDanado, true },
        {  -8.0f, -bz - 1.5f, 8.5f, 4.6f, 6.5f, casaRuinaOscuro, murallaGuerra, false },
        {   9.0f, -bz - 1.5f, 10.0f, 6.5f, 7.5f, casaRuinaClaro, tejadoDanado, true },
        {  25.0f, -bz - 1.5f, 8.5f, 5.0f, 6.5f, casaRuinaOscuro, murallaGuerra, false },

        { -24.0f,  bz + 1.5f, 8.5f, 5.2f, 6.5f, casaRuinaOscuro, murallaGuerra, false },
        {  -7.0f,  bz + 1.5f, 9.5f, 6.2f, 7.0f, casaRuinaClaro, tejadoDanado, true },
        {  10.0f,  bz + 1.5f, 8.5f, 4.8f, 6.5f, casaRuinaOscuro, murallaGuerra, false },
        {  25.0f,  bz + 1.5f, 9.0f, 5.6f, 7.0f, casaRuinaClaro, tejadoDanado, false },

        { -bx - 1.5f, -22.0f, 7.0f, 5.5f, 8.5f, casaRuinaClaro, tejadoDanado, true },
        { -bx - 1.5f,  -4.0f, 6.5f, 4.7f, 9.0f, casaRuinaOscuro, murallaGuerra, false },
        { -bx - 1.5f,  15.0f, 7.5f, 6.0f, 8.5f, casaRuinaClaro, tejadoDanado, false },

        {  bx + 1.5f, -22.0f, 7.5f, 6.2f, 8.5f, casaRuinaOscuro, murallaGuerra, true },
        {  bx + 1.5f,  -3.0f, 6.5f, 5.0f, 9.0f, casaRuinaClaro, tejadoDanado, false },
        {  bx + 1.5f,  16.0f, 7.0f, 5.4f, 8.5f, casaRuinaOscuro, murallaGuerra, false }
    };
}

static std::vector<BloqueMapa> ConstruirMapaZonaGuerra(float limiteX, float limiteZ, const std::vector<EdificioBorde>& edificios) {
    Color muroArena = { 138, 130, 118, 255 };
    Color muroOscuro = { 78, 80, 84, 255 };
    Color plataformaParkour = { 176, 104, 48, 255 };
    Color coberturaBaja = { 98, 105, 114, 255 };
    Color murallaGuerra = { 62, 65, 70, 255 };

    std::vector<BloqueMapa> bloques = {
        { { -10.0f, 1.5f,  10.0f }, {  8.0f, 3.0f, 1.2f }, muroArena, false, false },
        { {  10.0f, 1.5f,  10.0f }, {  8.0f, 3.0f, 1.2f }, muroArena, false, false },
        { { -16.0f, 1.5f,   0.0f }, {  1.2f, 3.0f, 10.0f }, muroOscuro, false, false },
        { {  16.0f, 1.5f,   0.0f }, {  1.2f, 3.0f, 10.0f }, muroOscuro, false, false },
        { {  -6.0f, 1.5f,  -4.0f }, {  9.0f, 3.0f, 1.2f }, muroArena, false, false },
        { {   8.0f, 1.5f,  -8.0f }, {  1.2f, 3.0f, 11.0f }, muroOscuro, false, false },
        { {  -8.0f, 1.5f, -16.0f }, { 12.0f, 3.0f, 1.2f }, muroArena, false, false },
        { {  12.0f, 1.5f, -18.0f }, { 10.0f, 3.0f, 1.2f }, muroArena, false, false },
        { {   0.0f, 1.5f,  18.0f }, { 14.0f, 3.0f, 1.2f }, muroOscuro, false, false },
        { { -22.0f, 1.5f, -12.0f }, {  1.2f, 3.0f, 12.0f }, muroArena, false, false },
        { {  22.0f, 1.5f,  12.0f }, {  1.2f, 3.0f, 12.0f }, muroArena, false, false },

        { {  0.0f, 0.55f,   6.0f }, {  3.6f, 1.1f, 1.0f }, coberturaBaja, false, false },
        { { -4.0f, 0.55f, -11.0f }, {  3.2f, 1.1f, 1.0f }, coberturaBaja, false, false },
        { {  3.0f, 0.55f,   0.0f }, {  1.0f, 1.1f, 3.4f }, coberturaBaja, false, false },

        { { -26.0f, 0.65f,  16.0f }, {  3.2f, 1.3f, 3.2f }, plataformaParkour, true, false },
        { { -26.0f, 1.30f,  10.5f }, {  3.2f, 2.6f, 3.2f }, plataformaParkour, true, false },
        { { -26.0f, 1.95f,   5.0f }, {  3.4f, 3.9f, 3.4f }, plataformaParkour, true, false },
        { { -21.5f, 2.50f,   5.0f }, {  3.8f, 5.0f, 3.8f }, plataformaParkour, true, false },

        { {  26.0f, 0.65f, -16.0f }, {  3.2f, 1.3f, 3.2f }, plataformaParkour, true, false },
        { {  26.0f, 1.30f, -10.5f }, {  3.2f, 2.6f, 3.2f }, plataformaParkour, true, false },
        { {  26.0f, 1.95f,  -5.0f }, {  3.4f, 3.9f, 3.4f }, plataformaParkour, true, false },
        { {  21.5f, 2.50f,  -5.0f }, {  3.8f, 5.0f, 3.8f }, plataformaParkour, true, false }
    };

    float bx = limiteX + 1.2f;
    float bz = limiteZ + 1.2f;
    float anchoTotalX = (bx * 2.0f) + 3.0f;
    float anchoTotalZ = (bz * 2.0f) + 3.0f;

    bloques.push_back({ { 0.0f, 3.2f, -bz }, { anchoTotalX, 6.4f, 1.8f }, murallaGuerra, false, true });
    bloques.push_back({ { 0.0f, 3.2f,  bz }, { anchoTotalX, 6.4f, 1.8f }, murallaGuerra, false, true });
    bloques.push_back({ { -bx, 3.2f, 0.0f }, { 1.8f, 6.4f, anchoTotalZ }, murallaGuerra, false, true });
    bloques.push_back({ {  bx, 3.2f, 0.0f }, { 1.8f, 6.4f, anchoTotalZ }, murallaGuerra, false, true });

    for (const auto& ed : edificios) {
        bloques.push_back({ { ed.x, ed.h * 0.5f, ed.z }, { ed.w, ed.h, ed.d }, ed.muro, false, true });
        bloques.push_back({ { ed.x, ed.h + 0.45f, ed.z }, { ed.w * 0.88f, 0.9f, ed.d * 0.88f }, ed.techo, false, true });
    }

    return bloques;
}

static std::vector<Escombro> GenerarEscombrosBorde(const std::vector<EdificioBorde>& edificios) {
    std::vector<Escombro> escombros;
    Color cascoteClaro = { 132, 126, 118, 255 };
    Color cascoteOscuro = { 74, 72, 70, 255 };
    Color tejaRota = { 116, 54, 42, 255 };

    for (const auto& ed : edificios) {
        for (int i = 0; i < 7; i++) {
            float ang = static_cast<float>(std::rand() % 360) * DEG2RAD;
            float distX = ed.w * 0.55f + static_cast<float>(std::rand() % 28) * 0.1f;
            float distZ = ed.d * 0.55f + static_cast<float>(std::rand() % 28) * 0.1f;

            float sx = 0.35f + static_cast<float>(std::rand() % 75) * 0.01f;
            float sy = 0.22f + static_cast<float>(std::rand() % 55) * 0.01f;
            float sz = 0.35f + static_cast<float>(std::rand() % 75) * 0.01f;

            Color col = cascoteClaro;
            if (i % 3 == 1) col = cascoteOscuro;
            else if (i % 3 == 2) col = tejaRota;

            escombros.push_back({
                { ed.x + std::cos(ang) * distX, sy * 0.5f, ed.z + std::sin(ang) * distZ },
                { sx, sy, sz },
                col
            });
        }
    }
    return escombros;
}

static std::vector<ParticulaHumo> GenerarHumoBorde(const std::vector<EdificioBorde>& edificios) {
    std::vector<ParticulaHumo> particulas;
    for (const auto& ed : edificios) {
        if (!ed.tieneHumo) continue;
        int numPart = 9;
        for (int i = 0; i < numPart; i++) {
            float prog = static_cast<float>(i) / static_cast<float>(numPart);
            float offX = static_cast<float>((std::rand() % 21) - 10) * 0.12f;
            float offZ = static_cast<float>((std::rand() % 21) - 10) * 0.12f;
            Vector3 origen = { ed.x + offX, ed.h + 0.9f, ed.z + offZ };
            particulas.push_back({
                origen,
                { origen.x, origen.y + prog * 14.0f, origen.z },
                0.75f + static_cast<float>(std::rand() % 45) * 0.01f,
                1.6f + static_cast<float>(std::rand() % 10) * 0.1f,
                0.45f + static_cast<float>(std::rand() % 8) * 0.05f,
                0.25f + static_cast<float>(std::rand() % 8) * 0.05f,
                static_cast<float>(std::rand() % 628) * 0.01f,
                prog
            });
        }
    }
    return particulas;
}

static void DibujarVentanasEdificioBorde(const EdificioBorde& ed) {
    Color marcoOscuro = { 42, 40, 38, 255 };
    Color cristalOscuro = { 34, 38, 44, 255 };

    float halfW = ed.w * 0.5f;
    float halfD = ed.d * 0.5f;
    float yBaja = ed.h * 0.34f;
    float yAlta = ed.h * 0.70f;

    float offsetsX[2] = { -ed.w * 0.24f, ed.w * 0.24f };
    for (int i = 0; i < 2; i++) {
        float vx = ed.x + offsetsX[i];
        DrawCube({ vx, yBaja, ed.z + halfD + 0.03f }, 1.15f, 1.05f, 0.10f, marcoOscuro);
        DrawCube({ vx, yBaja, ed.z + halfD + 0.05f }, 0.95f, 0.85f, 0.08f, cristalOscuro);
        if (ed.h >= 5.2f) {
            DrawCube({ vx, yAlta, ed.z + halfD + 0.03f }, 1.15f, 1.05f, 0.10f, marcoOscuro);
            DrawCube({ vx, yAlta, ed.z + halfD + 0.05f }, 0.95f, 0.85f, 0.08f, cristalOscuro);
        }

        DrawCube({ vx, yBaja, ed.z - halfD - 0.03f }, 1.15f, 1.05f, 0.10f, marcoOscuro);
        DrawCube({ vx, yBaja, ed.z - halfD - 0.05f }, 0.95f, 0.85f, 0.08f, cristalOscuro);
        if (ed.h >= 5.2f) {
            DrawCube({ vx, yAlta, ed.z - halfD - 0.03f }, 1.15f, 1.05f, 0.10f, marcoOscuro);
            DrawCube({ vx, yAlta, ed.z - halfD - 0.05f }, 0.95f, 0.85f, 0.08f, cristalOscuro);
        }
    }

    float offsetsZ[2] = { -ed.d * 0.22f, ed.d * 0.22f };
    for (int i = 0; i < 2; i++) {
        float vz = ed.z + offsetsZ[i];
        DrawCube({ ed.x + halfW + 0.03f, yBaja, vz }, 0.10f, 1.05f, 1.15f, marcoOscuro);
        DrawCube({ ed.x + halfW + 0.05f, yBaja, vz }, 0.08f, 0.85f, 0.95f, cristalOscuro);

        DrawCube({ ed.x - halfW - 0.03f, yBaja, vz }, 0.10f, 1.05f, 1.15f, marcoOscuro);
        DrawCube({ ed.x - halfW - 0.05f, yBaja, vz }, 0.08f, 0.85f, 0.95f, cristalOscuro);
    }
}

static void DibujarBloqueMapa(const BloqueMapa& b) {
    DrawCube(b.centro, b.tamano.x, b.tamano.y, b.tamano.z, b.color);

    float halfW = b.tamano.x * 0.5f;
    float halfH = b.tamano.y * 0.5f;
    float halfD = b.tamano.z * 0.5f;
    float topY = b.centro.y + halfH;
    float botY = b.centro.y - halfH;

    if (b.esPlataformaParkour) {
        Color bordeSuperior = { 215, 148, 86, 255 };
        Color estructuraMetal = { 52, 56, 62, 255 };
        DrawCube({ b.centro.x, topY - 0.06f, b.centro.z }, b.tamano.x + 0.08f, 0.12f, b.tamano.z + 0.08f, bordeSuperior);
        DrawCubeWires(b.centro, b.tamano.x, b.tamano.y, b.tamano.z, { 42, 44, 48, 255 });

        float offsetX = std::max(0.25f, halfW - 0.25f);
        float offsetZ = std::max(0.25f, halfD - 0.25f);
        float altoSoporte = std::max(0.2f, b.tamano.y);
        float centroSoporteY = botY + altoSoporte * 0.5f;

        DrawCube({ b.centro.x - offsetX, centroSoporteY, b.centro.z - offsetZ }, 0.26f, altoSoporte, 0.26f, estructuraMetal);
        DrawCube({ b.centro.x + offsetX, centroSoporteY, b.centro.z - offsetZ }, 0.26f, altoSoporte, 0.26f, estructuraMetal);
        DrawCube({ b.centro.x - offsetX, centroSoporteY, b.centro.z + offsetZ }, 0.26f, altoSoporte, 0.26f, estructuraMetal);
        DrawCube({ b.centro.x + offsetX, centroSoporteY, b.centro.z + offsetZ }, 0.26f, altoSoporte, 0.26f, estructuraMetal);
    } else {
        Color zocalo = { 56, 54, 52, 255 };
        Color albardilla = { 92, 94, 98, 255 };

        if (b.tamano.y > 0.8f) {
            DrawCube({ b.centro.x, botY + 0.14f, b.centro.z }, b.tamano.x + 0.04f, 0.28f, b.tamano.z + 0.04f, zocalo);
            DrawCube({ b.centro.x, topY - 0.06f, b.centro.z }, b.tamano.x + 0.06f, 0.12f, b.tamano.z + 0.06f, albardilla);
        }

        if (!b.esPerimetroGuerra && b.tamano.y >= 2.5f) {
            if (b.tamano.x > b.tamano.z + 2.0f) {
                DrawCube({ b.centro.x - halfW + 0.22f, b.centro.y, b.centro.z }, 0.44f, b.tamano.y + 0.04f, b.tamano.z + 0.14f, albardilla);
                DrawCube({ b.centro.x + halfW - 0.22f, b.centro.y, b.centro.z }, 0.44f, b.tamano.y + 0.04f, b.tamano.z + 0.14f, albardilla);
            } else if (b.tamano.z > b.tamano.x + 2.0f) {
                DrawCube({ b.centro.x, b.centro.y, b.centro.z - halfD + 0.22f }, b.tamano.x + 0.14f, b.tamano.y + 0.04f, 0.44f, albardilla);
                DrawCube({ b.centro.x, b.centro.y, b.centro.z + halfD - 0.22f }, b.tamano.x + 0.14f, b.tamano.y + 0.04f, 0.44f, albardilla);
            }
        }

        DrawCubeWires(b.centro, b.tamano.x, b.tamano.y, b.tamano.z, { 40, 42, 45, 255 });
    }
}

static void DibujarCheckpoint(const Checkpoint& cp, float tiempoGlobal) {
    Color baseCol = cp.activado ? Color{ 45, 195, 110, 255 } : Color{ 55, 135, 225, 255 };
    Color haloCol = cp.activado ? Color{ 80, 235, 145, 95 } : Color{ 110, 185, 255, 85 };

    DrawCylinder(cp.posicion, cp.radioActivacion * 0.75f, cp.radioActivacion * 0.85f, 0.14f, 24, baseCol);
    DrawCylinderWires(cp.posicion, cp.radioActivacion * 0.75f, cp.radioActivacion * 0.85f, 0.14f, 24, BLACK);

    float pulso = 0.9f + 0.15f * std::sin(tiempoGlobal * 4.0f);
    DrawCylinder({ cp.posicion.x, cp.posicion.y + 0.25f, cp.posicion.z },
                 cp.radioActivacion * pulso, cp.radioActivacion * pulso, 0.06f, 24, haloCol);
}

static void DibujarHumo(const ParticulaHumo& pt, float tiempoGlobal) {
    float escala = pt.radioBase * (0.65f + pt.progreso * 1.35f);
    unsigned char alpha = static_cast<unsigned char>(Clamp((1.0f - pt.progreso) * 195.0f, 0.0f, 195.0f));
    unsigned char gris = static_cast<unsigned char>(85 + pt.progreso * 75.0f);
    Color colHumo = { gris, gris, static_cast<unsigned char>(gris + 5), alpha };

    float ond = std::sin(tiempoGlobal * 2.2f + pt.fase) * 0.25f;
    DrawSphere({ pt.posicion.x + ond, pt.posicion.y, pt.posicion.z - ond * 0.5f }, escala, colHumo);
}

static void DibujarNube(const Nube& n) {
    Color blancoNube = { 248, 250, 252, 245 };
    Color sombraNube = { 215, 225, 238, 240 };
    float s = n.escala;

    DrawSphere({ n.posicion.x, n.posicion.y, n.posicion.z }, 2.4f * s, blancoNube);
    DrawSphere({ n.posicion.x - 2.0f * s, n.posicion.y - 0.3f * s, n.posicion.z + 0.4f * s }, 1.7f * s, sombraNube);
    DrawSphere({ n.posicion.x + 2.1f * s, n.posicion.y - 0.2f * s, n.posicion.z - 0.3f * s }, 1.8f * s, blancoNube);
    DrawSphere({ n.posicion.x + 0.4f * s, n.posicion.y + 0.9f * s, n.posicion.z + 0.2f * s }, 1.6f * s, blancoNube);
}

static void DibujarPersonaje(const Personaje& p, float tiempoGlobal) {
    float freq = p.persiguiendo ? 13.0f : 8.0f;
    float balanceo = std::sin(tiempoGlobal * freq + p.faseAnimacion) * (p.persiguiendo ? 0.09f : 0.06f);
    Vector3 base = p.posicion;

    Color trajeOscuro = p.persiguiendo ? Color{ 58, 28, 36, 255 } : Color{ 24, 32, 52, 255 };
    Color solapa = { 18, 24, 40, 255 };
    Color camisaBlanca = { 242, 245, 248, 255 };
    Color piel = p.persiguiendo ? Color{ 182, 194, 168, 255 } : Color{ 234, 188, 155, 255 };
    Color peloOscuro = { 34, 32, 36, 255 };
    Color canas = { 145, 148, 156, 255 };

    DrawCube({ base.x - 0.19f, base.y + 0.58f, base.z + balanceo * 1.5f }, 0.25f, 1.16f, 0.28f, trajeOscuro);
    DrawCube({ base.x + 0.19f, base.y + 0.58f, base.z - balanceo * 1.5f }, 0.25f, 1.16f, 0.28f, trajeOscuro);
    DrawCube({ base.x - 0.19f, base.y + 0.07f, base.z + 0.05f + balanceo * 1.5f }, 0.27f, 0.14f, 0.38f, BLACK);
    DrawCube({ base.x + 0.19f, base.y + 0.07f, base.z + 0.05f - balanceo * 1.5f }, 0.27f, 0.14f, 0.38f, BLACK);

    float yTorso = base.y + 1.62f + balanceo * 0.4f;
    DrawCube({ base.x, yTorso, base.z }, 0.76f, 0.96f, 0.38f, trajeOscuro);
    DrawCube({ base.x, yTorso + 0.06f, base.z + 0.195f }, 0.24f, 0.76f, 0.02f, camisaBlanca);
    DrawCube({ base.x - 0.15f, yTorso + 0.10f, base.z + 0.20f }, 0.08f, 0.65f, 0.02f, solapa);
    DrawCube({ base.x + 0.15f, yTorso + 0.10f, base.z + 0.20f }, 0.08f, 0.65f, 0.02f, solapa);

    float zBrazo = p.persiguiendo ? (base.z + 0.24f) : base.z;
    DrawCube({ base.x - 0.49f, yTorso - balanceo * 0.6f, zBrazo - balanceo }, 0.20f, 0.86f, 0.22f, trajeOscuro);
    DrawCube({ base.x + 0.49f, yTorso + balanceo * 0.6f, zBrazo + balanceo }, 0.20f, 0.86f, 0.22f, trajeOscuro);
    DrawSphere({ base.x - 0.49f, yTorso - 0.48f - balanceo * 0.6f, zBrazo - balanceo }, 0.10f, piel);
    DrawSphere({ base.x + 0.49f, yTorso - 0.48f + balanceo * 0.6f, zBrazo + balanceo }, 0.10f, piel);

    float yCabeza = base.y + 2.34f + balanceo * 0.5f;
    DrawSphere({ base.x, yCabeza, base.z }, 0.28f, piel);
    DrawSphere({ base.x, yCabeza + 0.08f, base.z - 0.04f }, 0.29f, peloOscuro);
    DrawCube({ base.x, yCabeza + 0.14f, base.z - 0.01f }, 0.50f, 0.18f, 0.48f, peloOscuro);
    DrawCube({ base.x - 0.25f, yCabeza + 0.05f, base.z - 0.02f }, 0.06f, 0.12f, 0.24f, canas);
    DrawCube({ base.x + 0.25f, yCabeza + 0.05f, base.z - 0.02f }, 0.06f, 0.12f, 0.24f, canas);
}

// Dibuja un AK-47 estilizado en primera persona en el HUD
static void DibujarAK47HUD(int anchoPantalla, int altoPantalla, float flashDisparo) {
    int retrocesoX = (flashDisparo > 0.0f) ? 14 : 0;
    int retrocesoY = (flashDisparo > 0.0f) ? 12 : 0;

    int baseX = anchoPantalla - 340 + retrocesoX;
    int baseY = altoPantalla - 150 + retrocesoY;

    Color madera = { 138, 72, 32, 255 };
    Color maderaOscura = { 96, 48, 20, 255 };
    Color metal = { 46, 49, 54, 255 };
    Color metalClaro = { 82, 86, 94, 255 };

    // Culata trasera y empuñadura de madera
    DrawRectangle(baseX - 35, baseY + 28, 95, 34, madera);
    DrawRectangleLines(baseX - 35, baseY + 28, 95, 34, BLACK);
    DrawRectangle(baseX + 55, baseY + 56, 26, 54, maderaOscura);
    DrawRectangleLines(baseX + 55, baseY + 56, 26, 54, BLACK);

    // Receptor principal y cubierta superior metálica
    DrawRectangle(baseX + 45, baseY + 18, 125, 42, metal);
    DrawRectangle(baseX + 52, baseY + 12, 110, 10, metalClaro);
    DrawRectangleLines(baseX + 45, baseY + 18, 125, 42, BLACK);

    // Cargador curvo característico del AK-47
    DrawRectangle(baseX + 102, baseY + 58, 30, 34, metal);
    DrawRectangle(baseX + 94, baseY + 86, 28, 32, metalClaro);
    DrawRectangle(baseX + 84, baseY + 112, 24, 24, metal);
    DrawRectangleLines(baseX + 84, baseY + 58, 48, 78, BLACK);

    // Guardamanos delantero de madera + tubo de gases y cañón
    DrawRectangle(baseX + 170, baseY + 24, 78, 26, madera);
    DrawRectangleLines(baseX + 170, baseY + 24, 78, 26, BLACK);
    DrawRectangle(baseX + 170, baseY + 12, 84, 10, metalClaro);
    DrawRectangle(baseX + 248, baseY + 22, 56, 12, metal);
    DrawRectangleLines(baseX + 248, baseY + 22, 56, 12, BLACK);

    // Alza trasera y punto de mira delantero
    DrawRectangle(baseX + 152, baseY + 4, 10, 10, BLACK);
    DrawRectangle(baseX + 292, baseY + 8, 8, 14, BLACK);

    // Fogonazo al disparar
    if (flashDisparo > 0.0f) {
        int bocaX = baseX + 312;
        int bocaY = baseY + 28;
        DrawCircle(bocaX, bocaY, 26, ORANGE);
        DrawCircle(bocaX, bocaY, 14, YELLOW);
    }
}

int main() {
    const int anchoPantalla = 1280;
    const int altoPantalla = 720;

    InitWindow(anchoPantalla, altoPantalla, "Mini Shooter 3D - AK-47 Zona de Guerra");
    SetTargetFPS(60);
    DisableCursor();

    std::srand(static_cast<unsigned int>(std::time(nullptr)));

    MotorFisicas fisicas;

    Camera3D camara = { 0 };
    camara.position = { 0.0f, fisicas.alturaOjos, 14.0f };
    camara.target = { 0.0f, fisicas.alturaOjos, 0.0f };
    camara.up = { 0.0f, 1.0f, 0.0f };
    camara.fovy = 65.0f;
    camara.projection = CAMERA_PERSPECTIVE;

    float jugadorBaseY = 0.0f;
    float jugadorVelY = 0.0f;
    bool jugadorEnSuelo = true;

    const int vidaMaxima = 100;
    int vidaJugador = vidaMaxima;
    float flashDano = 0.0f;
    float mensajeCheckpointTimer = 0.0f;
    bool jugadorDerrotado = false;

    Checkpoint checkpoint = {
        { 0.0f, 0.0f, 14.0f },
        2.6f,
        true,
        0
    };
    Vector3 posSpawnGuardada = { 0.0f, 0.0f, 14.0f };

    const float limiteX = 36.0f;
    const float limiteZ = 36.0f;
    const float radioJugador = 0.42f;

    std::vector<EdificioBorde> edificiosBorde = ObtenerEdificiosBorde(limiteX, limiteZ);
    std::vector<BloqueMapa> bloquesMapa = ConstruirMapaZonaGuerra(limiteX, limiteZ, edificiosBorde);
    std::vector<Escombro> escombrosBorde = GenerarEscombrosBorde(edificiosBorde);
    std::vector<ParticulaHumo> humoBorde = GenerarHumoBorde(edificiosBorde);

    std::vector<Nube> nubes = {
        { { -32.0f, 20.0f, -34.0f }, 1.4f, 1.3f },
        { {  -8.0f, 23.0f, -45.0f }, 1.7f, 1.0f },
        { {  18.0f, 19.5f, -28.0f }, 1.3f, 1.5f },
        { {  36.0f, 24.0f, -48.0f }, 1.8f, 0.9f },
        { { -42.0f, 21.0f, -15.0f }, 1.2f, 1.2f },
        { {  10.0f, 25.0f, -18.0f }, 1.4f, 1.4f },
        { { -20.0f, 22.0f,  15.0f }, 1.3f, 1.1f },
        { {  26.0f, 21.5f,  20.0f }, 1.5f, 1.2f }
    };

    std::vector<Personaje> personajes = {
        { { -4.0f, 0.0f,  6.0f }, { 0, 0, 0 }, 0.50f, 2.65f, DireccionAleatoria(), 2.4f, 4.5f, 2.2f, 0.0f, false, true, 0.0f, 0.0f },
        { {  4.0f, 0.0f,  6.0f }, { 0, 0, 0 }, 0.50f, 2.65f, DireccionAleatoria(), 2.8f, 4.7f, 1.7f, 0.0f, false, true, 0.0f, 1.2f },
        { {  0.0f, 0.0f,  2.0f }, { 0, 0, 0 }, 0.50f, 2.65f, DireccionAleatoria(), 2.2f, 4.4f, 2.8f, 0.0f, false, true, 0.0f, 2.4f },
        { { -5.0f, 0.0f, -8.0f }, { 0, 0, 0 }, 0.50f, 2.65f, DireccionAleatoria(), 3.0f, 4.8f, 1.5f, 0.0f, false, true, 0.0f, 3.6f },
        { {  6.0f, 0.0f, -10.0f}, { 0, 0, 0 }, 0.50f, 2.65f, DireccionAleatoria(), 2.6f, 4.5f, 2.4f, 0.0f, false, true, 0.0f, 4.8f },
        { {  0.0f, 0.0f, -14.0f}, { 0, 0, 0 }, 0.50f, 2.65f, DireccionAleatoria(), 2.9f, 4.6f, 2.0f, 0.0f, false, true, 0.0f, 6.0f }
    };

    int puntuacion = 0;
    float flashDisparo = 0.0f;
    float tiempoGlobal = 0.0f;

    while (!WindowShouldClose()) {
        float dt = GetFrameTime();
        tiempoGlobal += dt;

        if (flashDano > 0.0f) flashDano -= dt;
        if (mensajeCheckpointTimer > 0.0f) mensajeCheckpointTimer -= dt;
        if (flashDisparo > 0.0f) flashDisparo -= dt;

        if (jugadorDerrotado) {
            if (IsKeyPressed(KEY_R)) {
                vidaJugador = vidaMaxima;
                jugadorDerrotado = false;
                jugadorBaseY = 0.0f;
                jugadorVelY = 0.0f;
                jugadorEnSuelo = true;
                camara.position = { posSpawnGuardada.x, fisicas.alturaOjos, posSpawnGuardada.z };
                camara.target = { posSpawnGuardada.x, fisicas.alturaOjos, posSpawnGuardada.z - 8.0f };
                puntuacion = checkpoint.puntosGuardados;
                mensajeCheckpointTimer = 2.0f;
            }
        } else {
            Vector3 posPrevia = camara.position;
            UpdateCamera(&camara, CAMERA_FIRST_PERSON);

            float dx = camara.position.x - posPrevia.x;
            float dz = camara.position.z - posPrevia.z;

            float jugX = posPrevia.x;
            float jugZ = posPrevia.z;
            fisicas.MoverEnXZ(jugX, jugZ, jugadorBaseY, dx, dz, radioJugador, limiteX, limiteZ, bloquesMapa);

            if (IsKeyPressed(KEY_SPACE) && jugadorEnSuelo) {
                jugadorVelY = fisicas.fuerzaSalto;
                jugadorEnSuelo = false;
            }
            fisicas.ActualizarVertical(jugadorBaseY, jugadorVelY, jugadorEnSuelo, jugX, jugZ, radioJugador, dt, bloquesMapa);

            float nuevaCamY = jugadorBaseY + fisicas.alturaOjos;
            camara.target.x += (jugX - camara.position.x);
            camara.target.y += (nuevaCamY - camara.position.y);
            camara.target.z += (jugZ - camara.position.z);
            camara.position = { jugX, nuevaCamY, jugZ };

            float distCp = std::hypot(jugX - checkpoint.posicion.x, jugZ - checkpoint.posicion.z);
            if (distCp <= checkpoint.radioActivacion && (!checkpoint.activado || IsKeyPressed(KEY_E))) {
                checkpoint.activado = true;
                checkpoint.puntosGuardados = puntuacion;
                posSpawnGuardada = { jugX, 0.0f, jugZ };
                vidaJugador = vidaMaxima;
                mensajeCheckpointTimer = 2.0f;
            }

            if (IsMouseButtonPressed(MOUSE_BUTTON_LEFT)) {
                flashDisparo = 0.08f;

                Vector3 direccion = Vector3Normalize(Vector3Subtract(camara.target, camara.position));
                Ray rayoDisparo = { camara.position, direccion };

                float distanciaBloqueMasCercano = 1000.0f;
                for (const auto& b : bloquesMapa) {
                    BoundingBox cajaBloque = {
                        { b.centro.x - b.tamano.x * 0.5f, b.centro.y - b.tamano.y * 0.5f, b.centro.z - b.tamano.z * 0.5f },
                        { b.centro.x + b.tamano.x * 0.5f, b.centro.y + b.tamano.y * 0.5f, b.centro.z + b.tamano.z * 0.5f }
                    };
                    RayCollision colBloque = GetRayCollisionBox(rayoDisparo, cajaBloque);
                    if (colBloque.hit && colBloque.distance < distanciaBloqueMasCercano) {
                        distanciaBloqueMasCercano = colBloque.distance;
                    }
                }

                float distanciaMasCercana = distanciaBloqueMasCercano;
                int indiceImpactado = -1;

                for (int i = 0; i < (int)personajes.size(); i++) {
                    if (!personajes[i].activo) continue;

                    BoundingBox caja = {
                        {
                            personajes[i].posicion.x - personajes[i].radio,
                            personajes[i].posicion.y,
                            personajes[i].posicion.z - personajes[i].radio
                        },
                        {
                            personajes[i].posicion.x + personajes[i].radio,
                            personajes[i].posicion.y + personajes[i].altura,
                            personajes[i].posicion.z + personajes[i].radio
                        }
                    };

                    RayCollision colision = GetRayCollisionBox(rayoDisparo, caja);
                    if (colision.hit && colision.distance < distanciaMasCercana) {
                        distanciaMasCercana = colision.distance;
                        indiceImpactado = i;
                    }
                }

                if (indiceImpactado != -1) {
                    personajes[indiceImpactado].velocidad.x += direccion.x * 7.5f;
                    personajes[indiceImpactado].velocidad.z += direccion.z * 7.5f;
                    personajes[indiceImpactado].activo = false;
                    personajes[indiceImpactado].tiempoRespawn = 2.0f;
                    puntuacion += 100;
                }
            }
        }

        for (auto& n : nubes) {
            n.posicion.x += n.velocidad * dt;
            if (n.posicion.x > 58.0f) {
                n.posicion.x = -58.0f;
            }
        }

        for (auto& pt : humoBorde) {
            pt.progreso += (pt.velocidadSubida / 14.0f) * dt;
            if (pt.progreso >= 1.0f) {
                pt.progreso = 0.0f;
                pt.posicion = pt.origen;
            } else {
                pt.posicion.y = pt.origen.y + pt.progreso * 14.0f;
                pt.posicion.x += pt.derivaX * dt;
                pt.posicion.z += pt.derivaZ * dt;
            }
        }

        bool alguienAtacandoAhora = false;

        for (auto& p : personajes) {
            if (!p.activo) {
                p.tiempoRespawn -= dt;
                if (p.tiempoRespawn <= 0.0f) {
                    p.activo = true;
                    p.posicion = {
                        static_cast<float>((std::rand() % 37) - 18),
                        0.0f,
                        static_cast<float>((std::rand() % 37) - 18)
                    };
                    p.velocidad = { 0.0f, 0.0f, 0.0f };
                    fisicas.MoverEnXZ(p.posicion.x, p.posicion.z, p.posicion.y, 0.0f, 0.0f, p.radio, limiteX, limiteZ, bloquesMapa);
                    p.direccion = DireccionAleatoria();
                    p.velocidadPaseo = 2.2f + static_cast<float>(std::rand() % 15) * 0.1f;
                    p.tiempoCambioDir = 1.5f + static_cast<float>(std::rand() % 25) * 0.1f;
                    p.cooldownAtaque = 0.0f;
                    p.persiguiendo = false;
                    p.faseAnimacion = static_cast<float>(std::rand() % 10);
                }
                continue;
            }

            if (p.cooldownAtaque > 0.0f) {
                p.cooldownAtaque -= dt;
            }

            float dxJug = camara.position.x - p.posicion.x;
            float dzJug = camara.position.z - p.posicion.z;
            float distJug = std::hypot(dxJug, dzJug);

            p.persiguiendo = (!jugadorDerrotado && distJug <= 30.0f);

            float velActual = p.velocidadPaseo;
            if (p.persiguiendo) {
                if (distJug > 0.001f) {
                    p.direccion = { dxJug / distJug, dzJug / distJug };
                }
                velActual = p.velocidadPersecucion;

                if (distJug <= 0.5f && p.cooldownAtaque <= 0.0f) {
                    p.cooldownAtaque = 0.85f;
                    vidaJugador = std::max(0, vidaJugador - 15);
                    flashDano = 0.30f;
                    alguienAtacandoAhora = true;
                    if (vidaJugador <= 0) {
                        jugadorDerrotado = true;
                    }
                }
            } else {
                p.tiempoCambioDir -= dt;
                if (p.tiempoCambioDir <= 0.0f) {
                    p.direccion = DireccionAleatoria();
                    p.tiempoCambioDir = 1.5f + static_cast<float>(std::rand() % 25) * 0.1f;
                }
            }

            float vxTotal = p.direccion.x * velActual + p.velocidad.x;
            float vzTotal = p.direccion.y * velActual + p.velocidad.z;

            bool chocoMuro = false;
            fisicas.MoverEnXZ(p.posicion.x, p.posicion.z, p.posicion.y, vxTotal * dt, vzTotal * dt,
                              p.radio, limiteX - 1.5f, limiteZ - 1.5f, bloquesMapa, &chocoMuro);
            if (chocoMuro && !p.persiguiendo) {
                p.direccion = DireccionAleatoria();
                p.tiempoCambioDir = 1.2f;
                p.velocidad.x = 0.0f;
                p.velocidad.z = 0.0f;
            }

            p.velocidad.x = Lerp(p.velocidad.x, 0.0f, Clamp(fisicas.amortiguacionImpulso * dt, 0.0f, 1.0f));
            p.velocidad.z = Lerp(p.velocidad.z, 0.0f, Clamp(fisicas.amortiguacionImpulso * dt, 0.0f, 1.0f));

            bool enSueloObj = false;
            fisicas.ActualizarVertical(p.posicion.y, p.velocidad.y, enSueloObj, p.posicion.x, p.posicion.z, p.radio, dt, bloquesMapa);
        }

        fisicas.ResolverColisionPersonajes(personajes, limiteX, limiteZ, bloquesMapa);

        BeginDrawing();
            ClearBackground({ 115, 185, 245, 255 });

            BeginMode3D(camara);
                DrawSphere({ 40.0f, 36.0f, -65.0f }, 4.0f, { 255, 242, 175, 255 });

                for (const auto& n : nubes) {
                    DibujarNube(n);
                }

                DrawPlane({ 0.0f, 0.0f, 0.0f }, { 220.0f, 220.0f }, { 88, 152, 74, 255 });
                DrawCube({ 0.0f, 0.01f, 0.0f }, 12.0f, 0.02f, 120.0f, { 125, 128, 134, 255 });
                DrawCube({ 0.0f, 0.01f, 0.0f }, 120.0f, 0.02f, 120.0f, { 125, 128, 134, 255 });

                DibujarCheckpoint(checkpoint, tiempoGlobal);

                for (const auto& b : bloquesMapa) {
                    DibujarBloqueMapa(b);
                }

                for (const auto& ed : edificiosBorde) {
                    DibujarVentanasEdificioBorde(ed);
                }

                for (const auto& esc : escombrosBorde) {
                    DrawCube(esc.posicion, esc.tamano.x, esc.tamano.y, esc.tamano.z, esc.color);
                    DrawCubeWires(esc.posicion, esc.tamano.x, esc.tamano.y, esc.tamano.z, { 45, 42, 40, 255 });
                }

                for (const auto& p : personajes) {
                    if (p.activo) {
                        DibujarPersonaje(p, tiempoGlobal);
                    }
                }

                for (const auto& pt : humoBorde) {
                    DibujarHumo(pt, tiempoGlobal);
                }
            EndMode3D();

            if (flashDano > 0.0f) {
                unsigned char alphaDano = static_cast<unsigned char>(Clamp(flashDano * 360.0f, 0.0f, 130.0f));
                DrawRectangle(0, 0, anchoPantalla, altoPantalla, { 220, 30, 30, alphaDano });
            }

            DibujarAK47HUD(anchoPantalla, altoPantalla, flashDisparo);

            int cx = anchoPantalla / 2;
            int cy = altoPantalla / 2;
            DrawLine(cx - 12, cy, cx + 12, cy, GREEN);
            DrawLine(cx, cy - 12, cx, cy + 12, GREEN);
            DrawCircleLines(cx, cy, 4, GREEN);

            DrawText(TextFormat("PUNTOS: %d", puntuacion), 20, 18, 28, BLACK);

            int barX = 20;
            int barY = 56;
            int barW = 280;
            int barH = 30;
            float ratioVida = Clamp(static_cast<float>(vidaJugador) / static_cast<float>(vidaMaxima), 0.0f, 1.0f);
            Color colVida = (ratioVida > 0.5f) ? Color{ 40, 195, 80, 255 } :
                            (ratioVida > 0.25f) ? Color{ 235, 175, 35, 255 } : Color{ 220, 40, 40, 255 };

            DrawRectangle(barX, barY, barW, barH, { 20, 22, 26, 240 });
            DrawRectangle(barX + 3, barY + 3, static_cast<int>((barW - 6) * ratioVida), barH - 6, colVida);
            DrawRectangleLines(barX, barY, barW, barH, RAYWHITE);
            DrawText(TextFormat("VIDA: %d / %d", vidaJugador, vidaMaxima), barX + 10, barY + 5, 20, RAYWHITE);

            if (alguienAtacandoAhora || flashDano > 0.0f) {
                DrawText("¡TE ATACAN!", cx - 85, 55, 28, RED);
            }

            if (mensajeCheckpointTimer > 0.0f) {
                DrawText("CHECKPOINT GUARDADO - VIDA RESTAURADA", cx - 220, 95, 24, { 15, 120, 55, 255 });
            }

            if (jugadorDerrotado) {
                DrawRectangle(0, 0, anchoPantalla, altoPantalla, { 0, 0, 0, 165 });
                DrawText("HAS CAIDO", cx - 115, cy - 50, 44, RED);
                DrawText("Pulsa [R] para reaparecer en el Checkpoint", cx - 235, cy + 10, 24, RAYWHITE);
            }

            DrawText("WASD: Moverse | ESPACIO: Saltar | E: Checkpoint | Clic Izq: Disparar | ESC: Salir", 20, altoPantalla - 35, 20, BLACK);
            DrawFPS(anchoPantalla - 100, 20);
        EndDrawing();
    }

    EnableCursor();
    CloseWindow();
    return 0;
}
