# Processamento Paralelo de Imagens Médicas

Este projeto explora o processamento paralelo de imagens médicas para identificar regiões candidatas a anormalidades. A solução aplica o filtro Laplaciano da Gaussiana (LoG) em múltiplas escalas. Atualmente, a validação é feita com imagens sintéticas.

## Tecnologias

- C++17
- MPI
- OpenACC

## Compilação e execução

Compile cada implementação com o respectivo alvo do Makefile:

```bash
make sequencial
make mpi
make openacc
```

Execute os programas:

```bash
./log-sequencial
mpirun -np 4 ./log-mpi
./log-openacc
```

O programa MPI pode ser executado com outro número de processos, alterando `-np 4`. O alvo OpenACC é compilado com `-fopenacc`; a execução depende do suporte disponível no compilador e no ambiente.

## Contexto acadêmico

Trabalho da disciplina de Programação Paralela e Concorrente da Universidade Federal de Lavras (UFLA).

## Autores

- Caio
- Diego Oliveira
- Guilherme Lirio Miranda
