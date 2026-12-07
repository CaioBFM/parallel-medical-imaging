// Reusa o cálculo de cada executável com uma saída binária para o teste.
#define main programaPrincipal
#include IMPLEMENTACAO
#undef main

#include <fstream>

int main(int argc, char *argv[]) {
    if (argc != 3)
        return 1;

    int rank = 0;
    #ifdef TESTE_MPI
    int processos;
    MPI_Init(&argc, &argv);
    MPI_Comm_rank(MPI_COMM_WORLD, &rank);
    MPI_Comm_size(MPI_COMM_WORLD, &processos);
    #endif

    int largura;
    int altura;
    const auto imagem = lerImagemPGM(argv[1], largura, altura);
    #ifdef TESTE_MPI
    const auto mapas = aplicarLoGMultiescala(imagem, largura, altura, rank, processos, sigmasLoG);
    #else
    const auto mapas = aplicarLoGMultiescala(imagem, largura, altura, sigmasLoG);
    #endif

    int resultado = 0;
    if (rank == 0) {
        std::ofstream arquivo(argv[2], std::ios::binary);
        for (const auto &mapa : mapas) {
            arquivo.write(reinterpret_cast<const char *>(mapa.data()),
                          mapa.size() * sizeof(float));
        }
        const auto candidatos = detectarCandidatos(mapas, sigmasLoG, largura, altura, limiarLoG);
        for (const auto &c : candidatos) {
            arquivo.write(reinterpret_cast<const char *>(&c.x), sizeof(c.x));
            arquivo.write(reinterpret_cast<const char *>(&c.y), sizeof(c.y));
            arquivo.write(reinterpret_cast<const char *>(&c.sigma), sizeof(c.sigma));
            arquivo.write(reinterpret_cast<const char *>(&c.resposta), sizeof(c.resposta));
        }
        arquivo.close();
        resultado = arquivo ? 0 : 1;
    }
    #ifdef TESTE_MPI
    MPI_Finalize();
    #endif
    return resultado;
}
