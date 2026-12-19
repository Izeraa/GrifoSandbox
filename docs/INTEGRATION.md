# Integração com o ecossistema

A dependência é sempre consumidor -> contrato do Sandbox. O runtime
não conhece lógica de agente, de chapéu nem de engine gráfica.

## Grifo Agent (consumidor prioritário)

Adaptador de referência em `examples/grifo_agent_adapter.c`: pede
execução pela API pública com perfil e limites, recebe resultado
estruturado. O agente decide o quê; o Sandbox decide se pode e como
isola. Identidade declarada do agente não é autenticação.

## OpenHat (futuro, direto)

Requisitos e limites conhecidos hoje:

- Plataforma inicial do Sandbox é Linux x86_64; seccomp já cobre
  aarch64, mas a matriz de prova é x86_64.
- Plataformas móveis/ARM64 mudam o jogo: Android restringe user
  namespace e seccomp de aplicativo comum, e cgroup delegado não é
  garantido. Sem essas camadas, o Sandbox **recusa** o isolamento
  pedido em vez de degradar — OpenHat precisa tratar recusa como
  resposta normal, não como erro raro.
- O que viaja bem: contrato, JSON versionado, distribuições com
  hash, ambientes como diretórios e limites rlimit.
- O que não viaja sem prova nova: pivot_root, bind, procfs privado
  e qualquer afirmação de fronteira em aparelho móvel.

## VulkanFox (indireto)

O VulkanFox não consome o Sandbox como engine; ele se beneficia
executando **ferramentas** dentro da caixa: compiladores, tradutores
e workloads de build rodam com perfil `development`, limites e
ambiente persistente, enquanto a responsabilidade gráfica (Vulkan,
Wayland, janela) fica fora. Nada de GPU dentro do sandbox nesta
etapa: workload gráfico não é workload de caixa.

Fluxo típico: Build pede `run --security development
--environment DIR -- compilador ...`, recebe JSON versionado e
decide. Se o host não permite a camada pedida, a resposta é recusa
estruturada, nunca execução solta no host.
