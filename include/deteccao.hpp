#pragma once
#include <vector>

inline constexpr float limiarLoG = 80.0f;


// Armazena a posição, a escala e a resposta de um máximo detectado.
struct Candidato {
    int x;
    int y;
    float sigma;
    float resposta;
};


// Compara o pixel com seus vizinhos espaciais e nas escalas próximas.
// Retorna verdadeiro se a amostra for estritamente maior que as amostras
// vizinhas nas posições próximas e nas escalas adjacentes (vizinhança 3D).
inline bool ehMaximoLocal(
    const vector<vector<float>> &respostas,
    int largura,
    int escala,
    int x,
    int y) {
    float valorAtual = respostas[escala][y * largura + x];
    const int quantidadeEscalas = static_cast<int>(respostas.size());
    const int altura = static_cast<int>(respostas[escala].size()) / largura;

    for (int ds = -1; ds <= 1; ++ds) {
        int escalaVizinha = escala + ds;
        if (escalaVizinha < 0 || escalaVizinha >= quantidadeEscalas) {
            continue;
        }
        for (int dy = -1; dy <= 1; ++dy) {
            for (int dx = -1; dx <= 1; ++dx) {
                if (dx == 0 && dy == 0 && ds == 0) {
                    continue;
                }
                int vizinhoX = x + dx;
                int vizinhoY = y + dy;
                if (vizinhoX < 0 || vizinhoX >= largura || vizinhoY < 0 || vizinhoY >= altura) {
                    continue;
                }
                float valorVizinho = respostas[escalaVizinha][vizinhoY * largura + vizinhoX];
                if (valorVizinho >= valorAtual) {
                    return false;
                }
            }
        }
    }

    return true;
}

// Seleciona máximos locais cuja resposta ultrapassa o limiar.
// Filtra respostas acima do limiar e registra as que são máximos locais,
// associando cada posição ao sigma correspondente.
inline vector<Candidato> detectarCandidatos(
    const vector<vector<float>> &respostas,
    const vector<float> &sigmas,
    int largura,
    int altura,
    float limiar) {
    vector<Candidato> candidatos;

    for (size_t escala = 0; escala < respostas.size(); ++escala) {
        for (int y = 0; y < altura; ++y) {
            for (int x = 0; x < largura; ++x) {
                float valorAtual = respostas[escala][y * largura + x];
                if (valorAtual <= limiar)
                    continue;
                if (ehMaximoLocal(respostas, largura, static_cast<int>(escala), x, y))
                    candidatos.push_back({x, y, sigmas[escala], valorAtual});
            }
        }
    }

    return candidatos;
}
