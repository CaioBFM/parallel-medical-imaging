#pragma once

#include <algorithm>
#include <cmath>
#include <vector>
#include "kernel.hpp"

// Calcula [inicio, fim) a partir da imagem completa. O Laplaciano precisa de
// uma linha suavizada extra por lado. O passe vertical usa até raio linhas
// horizontais além dessa margem. Ambos os halos são limitados à imagem.
inline std::vector<float> calcularLoGFaixa(const std::vector<float> &imagem,
                                           int largura, int altura, float sigma,
                                           int inicio, int fim) {
    if (inicio == fim) {
        return {};
    }

    const int raio = static_cast<int>(std::ceil(3 * sigma));
    const auto pesos = gerarKernelGaussiano1D(sigma, raio);
    const int inicioSuavizada = std::max(0, inicio - 1);
    const int fimSuavizada = fim + std::min(altura - fim, 1);
    const int inicioHorizontal = std::max(0, inicioSuavizada - raio);
    const int fimHorizontal = fimSuavizada + std::min(altura - fimSuavizada, raio);

    std::vector<float> horizontal((fimHorizontal - inicioHorizontal) * largura);
    for (int y = inicioHorizontal; y < fimHorizontal; ++y) {
        const float *linha = imagem.data() + y * largura;
        for (int x = 0; x < largura; ++x) {
            horizontal[(y - inicioHorizontal) * largura + x] =
                suavizarPixelHorizontal(linha, x, largura, pesos.data(), raio);
        }
    }

    std::vector<float> suavizada((fimSuavizada - inicioSuavizada) * largura);
    for (int y = inicioSuavizada; y < fimSuavizada; ++y) {
        for (int x = 0; x < largura; ++x) {
            suavizada[(y - inicioSuavizada) * largura + x] =
                suavizarPixelVertical(horizontal.data(), x, y, largura, altura,
                                      inicioHorizontal, pesos.data(), raio);
        }
    }

    const float normalizacao = -sigma * sigma;
    std::vector<float> resposta((fim - inicio) * largura);
    for (int y = inicio; y < fim; ++y) {
        for (int x = 0; x < largura; ++x) {
            resposta[(y - inicio) * largura + x] = normalizacao *
                aplicarLaplacianoPixel(suavizada.data(), x, y, largura, altura, inicioSuavizada);
        }
    }
    return resposta;
}
