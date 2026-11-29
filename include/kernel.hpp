#pragma once
#include <vector>
#include <cmath>

using namespace std;

// Cria o kernel Laplaciano usado na etapa de detecção de bordas.
// Kernel discreto do Laplaciano em quatro vizinhos, usado para realçar
// variações locais de intensidade após a suavização Gaussiana.
inline vector<float> gerarKernelLaplaciano() {
    return {
        0.0f, 1.0f, 0.0f,
        1.0f, -4.0f, 1.0f,
        0.0f, 1.0f, 0.0f};
}

// Gera e normaliza os pesos da suavização Gaussiana.
// Cria o kernel Gaussiano amostrando exp(-(x² + y²)/(2 sigma²))
// em uma grade quadrada e divide cada peso pela soma total.
inline vector<float> gerarKernelGaussiano(float sigma, int tamanhoKernel) {
    vector<float> kernel(tamanhoKernel * tamanhoKernel);
    int raio = tamanhoKernel / 2;
    float soma = 0.0f;

    for (int y = -raio; y <= raio; ++y) {
        for (int x = -raio; x <= raio; ++x) {
            float peso = exp(-(x * x + y * y) / (2.0f * sigma * sigma));
            kernel[(y + raio) * tamanhoKernel + (x + raio)] = peso;
            soma += peso;
        }
    }

    for (auto &valor : kernel) {
        valor = valor / soma;
    }

    return kernel;
}
