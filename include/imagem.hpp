#pragma once

#include <algorithm>
#include <fstream>
#include <string>
#include <vector>

using namespace std;

// Preenche uma imagem com um círculo de intensidade definida.
inline void desenharCirculo(vector<float> &imagem,
                            int largura,
                            int altura,
                            int centroX,
                            int centroY,
                            int raio,
                            float intensidade) {
    for (int j = 0; j < altura; ++j) {
        for (int i = 0; i < largura; ++i) {
            int dx = i - centroX;
            int dy = j - centroY;

            if (dx * dx + dy * dy <= raio * raio) {
                imagem[j * largura + i] = intensidade;
            }
        }
    }
}

// Grava a imagem no formato PGM em texto (P2).
inline void salvarImagem(const vector<float> &imagem,
                         int largura,
                         int altura,
                         const string &caminho) {
    ofstream arquivo(caminho);

    arquivo << "P2\n";
    arquivo << largura << " " << altura << "\n";
    arquivo << "255\n";

    for (int y = 0; y < altura; y++) {
        for (int x = 0; x < largura; x++) {
            int pixel = static_cast<int>(imagem[y * largura + x]);
            arquivo << clamp(pixel, 0, 255) << " ";
        }

        arquivo << "\n";
    }

    arquivo.close();
}
