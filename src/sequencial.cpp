#include <iostream>
#include <vector>
#include <fstream>
#include <algorithm>
#include <cmath>
#include <utility>

using namespace std;

// Armazena a posição, a escala e a resposta de um máximo detectado.
struct Candidato {
    int x;
    int y;
    float sigma;
    float resposta;
};

// Desenha um disco preenchido na imagem usando a equação do círculo:
// dx² + dy² <= raio².
void desenharCirculo(
    vector<float> &imagem,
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

// Cria o kernel Gaussiano amostrando exp(-(x² + y²)/(2 sigma²))
// em uma grade quadrada e divide cada peso pela soma total.
vector<float> gerarKernelGaussiano(float sigma, int tamanhoKernel) {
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

// Kernel discreto do Laplaciano em quatro vizinhos, usado para realçar
// variações locais de intensidade após a suavização Gaussiana.
vector<float> gerarKernelLaplaciano() {
    return {
        0.0f, 1.0f, 0.0f,
        1.0f, -4.0f, 1.0f,
        0.0f, 1.0f, 0.0f};
}

// Aplica o produto de cada janela da imagem pelos pesos do kernel e soma
// os produtos. Nas bordas, clamp replica o pixel mais próximo.
vector<float> convolucao(
    const vector<float> &imagem,
    int largura,
    int altura,
    const vector<float> &kernel,
    int tamanhoKernel) {
    vector<float> resultado(largura * altura, 0.0f);
    int raio = tamanhoKernel / 2;

    for (int y = 0; y < altura; ++y) {
        for (int x = 0; x < largura; ++x) {
            float soma = 0.0f;

            for (int ky = -raio; ky <= raio; ++ky) {
                for (int kx = -raio; kx <= raio; ++kx) {
                    int vizinhoX = clamp(x + kx, 0, largura - 1);
                    int vizinhoY = clamp(y + ky, 0, altura - 1);
                    float peso = kernel[(ky + raio) * tamanhoKernel + (kx + raio)];
                    soma += imagem[vizinhoY * largura + vizinhoX] * peso;
                }
            }

            resultado[y * largura + x] = soma;
        }
    }

    return resultado;
}

// Calcula uma resposta LoG para cada sigma: suaviza com Gaussiana, aplica
// o Laplaciano e normaliza por escala multiplicando por -sigma².
vector<vector<float>> aplicarLoGMultiescala(
    const vector<float> &imagem,
    int largura,
    int altura,
    const vector<float> &sigmas) {
    vector<vector<float>> respostas;
    vector<float> kernelLaplaciano = gerarKernelLaplaciano();

    for (float sigma : sigmas) {
        int tamanhoKernelGaussiano = 2 * ceil(3 * sigma) + 1;
        vector<float> kernelGaussiano = gerarKernelGaussiano(sigma, tamanhoKernelGaussiano);
        vector<float> imagemSuavizada = convolucao(imagem, largura, altura, kernelGaussiano, tamanhoKernelGaussiano);
        vector<float> respostaLoG = convolucao(imagemSuavizada, largura, altura, kernelLaplaciano, 3);

        for (float &valor : respostaLoG) {
            valor = valor * (-sigma * sigma);
        }

        respostas.push_back(std::move(respostaLoG));
    }

    return respostas;
}

// Retorna verdadeiro se a amostra for estritamente maior que as amostras
// vizinhas nas posições próximas e nas escalas adjacentes (vizinhança 3D).
bool ehMaximoLocal(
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

// Filtra respostas acima do limiar e registra as que são máximos locais,
// associando cada posição ao sigma correspondente.
vector<Candidato> detectarCandidatos(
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

// Grava a matriz como imagem PGM ASCII (P2), limitando pixels ao intervalo
// representável de 0 a 255.
void salvarImagem(
    const vector<float> &imagem,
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

// Monta a imagem sintética, executa o detector LoG e exibe os candidatos.
int main() {
    const int largura = 128;
    const int altura = 128;

    vector<float> imagem(largura * altura, 20.0f);

    desenharCirculo(imagem, largura, altura, 25, 25, 3, 220.0f);
    desenharCirculo(imagem, largura, altura, 90, 35, 6, 220.0f);
    desenharCirculo(imagem, largura, altura, 65, 95, 10, 220.0f);

    vector<float> sigmas = {1, 2, 3, 4, 5, 7, 9};

    vector<vector<float>> respostas =
        aplicarLoGMultiescala(imagem, largura, altura, sigmas);

    vector<Candidato> candidatos =
        detectarCandidatos(respostas, sigmas, largura, altura, 80.0f);

    cout << "Candidatos encontrados: " << candidatos.size() << endl;

    for (const auto& candidato : candidatos) {
        cout << "X: " << candidato.x
             << " | Y: " << candidato.y
             << " | Sigma: " << candidato.sigma
             << " | Resposta: " << candidato.resposta
             << endl;
    }

    salvarImagem(imagem, largura, altura, "data/sintetica.pgm");

    return 0;
}
