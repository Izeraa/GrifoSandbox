# Grifo Sandbox — Critérios de conclusão e validação

## Regra principal

**Nenhuma funcionalidade será considerada concluída apenas porque compila.**

Sua conclusão exige:
1. contrato e comportamento esperado definidos;
2. implementação revisada em relação ao contrato;
3. testes que exercitem o comportamento relevante;
4. limitações, dependências de kernel e condições de execução documentadas;
5. resultado verificável no ambiente em que a propriedade precisa funcionar.

Compilação é uma etapa necessária, mas não comprova comportamento, isolamento ou segurança.

## Estados de validação

| Estado | Significado | Como interpretar |
|---|---|---|
| **PASS** | O teste executou e comprovou a propriedade definida. | Evidência positiva, limitada ao cenário, arquitetura, kernel e ambiente testados. |
| **FAIL** | O teste executou e encontrou violação ou resultado inesperado. | A propriedade não está comprovada; corrigir antes de declarar concluída. |
| **SKIP** | O teste não foi executado ou o ambiente não permitiu exercitá-lo. | Resultado desconhecido. Nunca conta como PASS. |

Um teste condicional que reporta SKIP não comprova o comportamento protegido por esse teste. O sucesso geral do workflow também não transforma SKIPs em aprovações.

## Camadas de evidência

Registrar separadamente:
- **BUILD:** compilação e ligação concluídas com as flags de warning configuradas.
- **TEST:** testes automatizados executados e seus resultados individuais.
- **INTEGRATION:** interação real entre módulos e processos.
- **PRIVILEGED:** cenários que dependem de namespaces, mounts, cgroups ou capabilities.
- **SECURITY:** propriedades de segurança efetivamente observadas, com condições e limites explícitos.

Um BUILD PASS não implica TEST PASS. Um TEST PASS com cenários privilegiados em SKIP não implica isolamento privilegiado comprovado. Uma suíte verde pode conter SKIPs; eles devem permanecer visíveis no relatório.

## Regras para testes de isolamento e segurança

- Testar o caminho positivo e caminhos de falha; validar também que o comando não é executado quando uma etapa obrigatória falha.
- Verificar estado real do kernel e efeitos observáveis, não apenas códigos de retorno internos.
- Registrar arquitetura, kernel, permissões, namespaces disponíveis e configuração de cgroups quando forem relevantes.
- Não ampliar uma allowlist seccomp automaticamente para fazer um teste passar. Cada syscall precisa de justificativa e revisão.
- Não afirmar que pivot_root, namespaces, cgroups, capabilities ou seccomp isolam o host sem testes que exercitem a propriedade correspondente.
- Quando o ambiente impedir um teste, registrar SKIP e indicar qual ambiente é necessário para obter evidência positiva.
- Documentar o que a implementação não garante. Ausência de falha em um teste não equivale a prova geral de segurança.

## Escopo e mudanças

A autorização para implementar diretamente na branch principal pode ser contínua dentro do escopo concedido pelo responsável. Ela não autoriza expansão automática de objetivos, remoção de controles de segurança ou ocultação de limitações. Mudanças de contrato, aumento de privilégios ou enfraquecimento de isolamento exigem justificativa técnica explícita e validação correspondente.

## Estado

Estes critérios são regras do projeto. Cada módulo deve manter seu próprio estado de implementação e evidências; este documento define como interpretar essas evidências, não declara módulos concluídos.
