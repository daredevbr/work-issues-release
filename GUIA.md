# Work Issues 0.6.0 · guia da carreira de Lucia

[English guide](GUIDE.md)

**Para LARP e VODKA no Windows x64.** Com Lucia em modo livre, abra **QoS** para consultar a próxima tarefa. Depois da proposta particular de Boobie Ike pelo **Onlygram**, peça uma reunião na **recepção do Jack of Hearts**. Em **Stripper** você pode ver o nível e a situação das três casas.

O **Work Issues (WI)** cuida da profissão e das páginas do QoS. O **Adult Enterprise (AE)** apresenta os aplicativos no telefone, reúne as conversas no Onlygram e conduz as cenas. O **TMHT é opcional** e pode ter sua própria conversa no Onlygram. O WI preserva as conversas da campanha.

[Instalar](#preparar-a-instalação) · [Atualizar](#atualizar-e-voltar) · [Migrar da 0.5.1](#migrar-da-051) · [Usar o celular](#usar-o-celular) · [Fazer a prova](#a-prova-com-boobie) · [Consultar cachês](#progressão-e-cachês) · [Descansar](#limite-e-descanso)

## Preparar a instalação

Termine o turno e as cenas, espere Lucia voltar à roupa civil, salve e feche o jogo e o launcher. Guarde seus saves, os instaladores, as pastas de histórico, as traduções, as configurações e a biblioteca de animações em uma cópia separada. Abra um gerenciador de cada vez, fora da pasta do jogo.

| Componente | Edição compatível |
|---|---|
| Jogo e runner | Modo história offline, Scarlett 1.0.2.1, LARP ou VODKA para Windows x64 |
| VISE | Pacote Windows x64 com o ViceHook integrado e o perfil 1.0.2.1. Recomendamos VISE 1.1.0 ou mais recente. Outras versões podem não funcionar. |
| Adult Enterprise | Módulo normal 0.6.0 e manifesto com as somas indicadas em **Detalhes**, com Onlygram |
| Work Issues | 0.6.0 para LARP e VODKA, gerenciador para .NET Framework 4.8 |

### Onde os mods ficam

A janela começa sem destino. Clique em **Escolher…** e selecione a pasta da cópia desejada. Para testar uma cópia, evite **Padrão do LMB**, que abre a pasta habitual do More Better.

| Runner | Pasta a selecionar | Destino padrão |
|---|---|---|
| LARP More Better | Raiz do More Better ou a subpasta `bin` que contém `larp.exe` | `bin/plugins` |
| LARP direto | Pasta do executável do LARP | `plugins` |
| VODKA | Raiz que contém `vodka.exe` | `plugins` |

Use uma instalação por pasta. O Setup lê `plugins_dir` em `[vise]` no `vise.ini` ao lado de `vise_core.dll`. Se estiver configurado `extras/asi`, o destino será `bin/extras/asi` no More Better e `extras/asi` ao lado de `vodka.exe` no VODKA. Confira o campo **Destino**. A pasta `mods` do carregador nativo deve ficar livre de duplicatas do par.

A janela mostra a versão indicada por `vise-bundle.json` quando disponível. Se ela não estiver indicada, o Setup ainda confere as três DLLs do VISE para Windows x64, o perfil e a configuração. O número da versão não impede a instalação. A conferência dos arquivos por si só não garante que o runner carregará os módulos ou a partida.

Use a pasta de plugins já preparada pelo VISE e um caminho local curto, com menos de 150 caracteres. Mantenha o diretório `profiles` original, os serviços de telefone, texto e save habilitados e `game_tick=frame`. No More Better desative `clean_launch` para carregar mods. O instalador não ajusta o VISE, o launcher ou a biblioteca.

Verifique também os pacotes nativos. O VISE dá prioridade a um pacote que declare `WorkIssues.asi` ou `AdultEnterprise.asi`, mesmo se o módulo nele estiver ausente. Se o instalador apontar um conflito, confira o `vise.mod.json` indicado e desative o pacote correspondente pelo VISE antes de continuar. Por padrão, os pacotes ficam na pasta `packages` ao lado de `scripts`, em `bin/packages` no More Better. Se mudou `scripts_dir`, confira a pasta `packages` ao lado desse diretório. O instalador deixa esses pacotes intactos.

No destino escolhido ficam `AdultEnterprise.asi`, `AdultEnterprise.manifest.json`, a pasta `AdultEnterprise` da biblioteca, `WorkIssues.asi` e a pasta `WorkIssues`. As pastas `WorkIssues.backup` e `AdultEnterprise.backup` ficam junto ao executável do runner. Não as mova para o destino dos plugins.

### Instalar

O jogo e seus arquivos originais ficam por sua conta. O WI altera o modo história durante a partida e grava progresso da profissão pelo VISE. Use uma cópia legítima, faça backup da partida e leia os [avisos e créditos](NOTICE.md). Este mod é destinado a adultos.

**Escolha uma forma de instalação para cada módulo.** Guarde o instalador ou a lista dos arquivos que copiou. Instale o Adult Enterprise (AE) primeiro. Os módulos do WI e do AE devem ficar lado a lado na mesma pasta de plugins.

1. Instale o pacote completo do VISE, com o ViceHook dele, na cópia que vai usar. Confira o destino real no `vise.ini`. Mantenha essa pasta de plugins já criada.
2. Abra `AdultEnterprise-0.6.0-Setup.exe`. Com a biblioteca ausente, o instalador baixa e converte automaticamente a base OStimNG. Permita que termine. Se você escolheu o ZIP manual do AE, instale os arquivos seguindo o guia dele e, para obter a primeira base, abra `AE-Animation-Manager.exe`. Preserve uma biblioteca já existente.
3. Execute `WorkIssues-0.6.0-Setup.exe` fora da pasta do jogo. O instalador abre em português brasileiro nos sistemas em português e em inglês nos demais. Alterne entre **Português (Brasil)** e **English** no alto da janela. A troca vale só para o instalador nesta sessão e mantém a pasta e suas escolhas. O idioma do jogo e os INIs permanecem intactos. Clique em **Escolher…**, selecione a mesma cópia e confira **Destino**. Clique em **Instalar Work Issues**. Se forem oferecidos ajustes arquivados, aceite a importação somente para a remoção correspondente.
4. Use **Conferir arquivos** e **Detalhes**. Para conferir a biblioteca ou acrescentar pacotes compatíveis, use `AE-Animation-Manager.exe` com o jogo fechado. Se faltarem as cenas de abertura, o Extra pode ficar indisponível. O TMHT é opcional.

### Instalação manual do WI

Extraia `WorkIssues-0.6.0-Manual.zip` em uma pasta separada. Abra a pasta `plugins` extraída e copie **o conteúdo dela** para o destino real do VISE. Se o destino já tiver arquivos do WI, interrompa e siga a seção [Atualizar e voltar](#atualizar-e-voltar). Com os caminhos padrão, `WorkIssues.asi` vai em `bin/plugins` no More Better e em `plugins` no LARP direto e no VODKA. Com `plugins_dir=extras/asi`, copie o mesmo conteúdo para `extras/asi` ao lado do núcleo do VISE. Evite criar `plugins/plugins`.

| Arquivo a partir do destino real | Uso |
|---|---|
| `WorkIssues.asi` | Módulo do jogo |
| `WorkIssues/WorkIssues.ini` | Ajustes |
| `WorkIssues/locales/en.ini` | Inglês |
| `WorkIssues/locales/pt-BR.ini` | Português |

O manual do WI não inclui o AE, o VISE ou pacotes de animação. Deixe os guias e licenças fora dos plugins. A cópia manual não gera recibo. Para removê-la, feche o jogo e o launcher, guarde os ajustes e retire apenas os quatro arquivos que copiou. Preserve os arquivos de terceiros e os seus dados. O Setup recusa assumir arquivos sem recibo.

### Atualizar e voltar

**Antes de trocar de edição**, termine o atendimento e o turno. Guarde em separado uma partida anterior, os instaladores exatos, os três INIs, a pasta de plugins, a biblioteca, os favoritos e os históricos. Feche o jogo e o launcher.

1. Para uma instalação gerenciada, retire primeiro o WI com **Remover** no Setup de origem. Preserve `WorkIssues.backup`. Se houver operação interrompida, use **Recuperar** na ferramenta que a iniciou antes de continuar. Se o AE ou o VISE mudar, retire os demais clientes dependentes e depois o AE com as respectivas ferramentas originais.
2. Se trocar o VISE, use o pacote completo no mesmo runtime e conserve a mesma pasta de plugins. Use o instalador correspondente para cada versão do AE. Mantenha `AdultEnterprise.ini`, a biblioteca e os favoritos. Com o par correto do AE já instalado, siga [Instalar](#instalar) para o WI.
3. Importe as personalizações da última remoção concluída nesse local e confira os três INIs. Os padrões reconhecidos podem receber textos e chaves novos. Os arquivos originais continuam no histórico. Em uma instalação manual, guarde os três arquivos antigos e passe as suas alterações para os arquivos novos chave por chave.
4. Para voltar, retire os módulos novos na mesma ordem, restaure a base e o par exatos da origem, recupere os ajustes daquela versão e confira pelo instalador de origem. Para voltar a uma versão que não lê os saves novos, use a partida separada antes da troca. O Setup não modifica saves.

Se o programa indicar arquivos repetidos, procure outra cópia do par em `mods`, em `plugins` e no destino configurado. Remova a duplicata pelo método que a instalou. No VODKA antigo em `mods`, use o gerenciador antigo para a retirada e guarde os INIs para migração manual. Deixe os históricos de cada cópia em suas próprias pastas.

### Migrar da 0.5.1

Mantenha o VISE 0.9.10 e o ViceHook 0.30.0 originais até retirar o WI e o AE 0.5.1. Depois siga [Atualizar e voltar](#atualizar-e-voltar). A primeira instalação da carreira preserva o convite já recebido, a carteira e os totais das casas. Comece no nível 1 e faça a prova no Jack. Se a instalação anterior tinha tempos personalizados de abraço ou beijo, confira `HugSeconds` e `KissSeconds` após a importação.

Para voltar à 0.5.1 após a remoção da 0.6.0, recoloque o conjunto original com os INIs padrão. Antes de editá-los, abra o Setup do WI 0.6.0 e escolha **Restaurar ajustes** se disponível. Só os três INIs da remoção compatível são restaurados. Use os backups próprios se a opção estiver indisponível. Confira pelo Setup 0.5.1.

### Linha de comando opcional

Informe o caminho real da cópia. Uma ação de escrita exige `--runner`. A janela e a linha de comando usam o mesmo gerenciador. Use `--lang pt-BR` para português ou `--lang en` para inglês. Sem `--lang`, a saída continua em português. Os comandos, os caminhos e os arquivos exportados permanecem iguais.

```powershell
.\WorkIssues-0.6.0-Setup.exe --lang pt-BR --runner "D:\Copias\More Better" --action Status
.\WorkIssues-0.6.0-Setup.exe --lang pt-BR --runner "D:\Copias\VODKA" --action Check
```

Para instalar, use `--action Install`. Se houver personalizações arquivadas, acrescente `--settings-from ID_DA_INSTALACAO/ID_DA_REMOCAO` com os dois identificadores mostrados em **Status**. Para retirar o WI, use o Setup correspondente com `--action Remove`. O botão **Código-fonte** exporta `WorkIssues-0.6.0-source.zip`.

## Usar o celular

O **QoS** tem ícone próprio no celular de Lucia desde o primeiro acesso em modo livre. Na tela **Profissões**, escolha **Stripper** para consultar a barra de progresso, a próxima tarefa e os clubes. Abra uma casa para ver os cachês da faixa atual, os totais e o turno em andamento. **Configurações** fica na tela inicial do QoS.

A proposta é um segredo entre Lucia e Boobie. A conversa só aparece no **Onlygram** de Lucia quando a primeira mensagem chega. Por padrão, conclua *Hora do Boobie* e volte ao modo livre com Lucia e o celular guardado. Ao receber **Nova mensagem no Onlygram**, abra a conversa e avance pelos três trechos. Se aparecer **Digitando...**, aguarde a continuação. Use **Ler mais** para avançar pelas convocações e pelos recados de Boobie. As setas permitem rever os trechos. No fim, **Abrir QoS** leva à mesma tela do ícone.

**Se você já usa a carreira**, continue da etapa gravada. O nível, as missões pagas e o histórico de leitura permanecem. A mudança de formato da cota está explicada em [Limite e descanso](#limite-e-descanso).

| Ação no celular | Controle | Teclado |
|---|---|---|
| Percorrer opções ou trechos | Direcional para cima ou para baixo | ↑ ou ↓ |
| Abrir ou confirmar | A | Enter ou Espaço |
| Voltar um nível | B | Backspace ou Esc |
| Alternar idioma do WI | X | Tab |
| Percorrer páginas de um texto comprido | LB ou RB | Page Up ou Page Down |

Na conversa, **B** retorna à caixa do Onlygram. **Na raiz do QoS, B sempre volta à grade do celular**, inclusive quando você entrou pelo link. Solte o botão antes da próxima ação.

### Configurações do QoS

As escolhas ficam no save atual e valem para os três clubes, com valores base separados por casa.

- **Mostrar QoS** fica disponível após o convite completo. Para recuperar o ícone oculto, use **Onlygram → Boobie Ike → Abrir QoS → Configurações**. Ative a opção e reabra o celular. Se estiver bloqueada por `PhoneTile=false`, mude para `PhoneTile=true` em `WorkIssues.ini` com o jogo fechado.
- **Atendimento** permite escolher **Homens** ou **Todos** e ligar ou desligar particulares e Extras. Com `DirectExtras=false` no INI, o Extra comum só aparece depois de uma particular.
- **Remuneração** permite ajustar as bases de cada clube e as gorjetas na pista. Escolha o clube e o serviço, selecione os dígitos de um valor inteiro de 1 a 999.999, use **Confirmar** e depois **Salvar valores**. Sair antes de salvar descarta a edição. Enquanto não houver ajuste no save, valem as bases do INI.
- **Idioma** alterna entre padrão, português e inglês.
- **Redefinir profissão → Stripper** exige confirmação. Use fora de turno e depois do convite. A redefinição apaga o histórico, as tarefas, os limites acumulados e o progresso dessa profissão no save atual. Lucia volta ao nível 1 e precisa fazer a prova. O convite, o idioma, as preferências, a carteira e os demais saves permanecem.

## Trabalhar nos clubes

Com o convite completo, guarde o telefone e peça a reunião **na recepção do Jack of Hearts**, logo após a entrada. As outras duas recepções indicam o caminho. Use o comando contextual na tela, **U** ou segure a direita do direcional. Depois de passar na prova, use **Trabalhar** na recepção de uma casa disponível. No **Nine1Nine**, fale com a atendente no saguão, antes da pista. No **Delights**, vá à bilheteria à direita da entrada.

**Delights** exige a conclusão de *Hora do Boobie* e *First Impressions*, mesmo que as portas estejam abertas antes disso ou que você configure um convite antecipado. Há cinco barras no Delights, duas no Jack of Hearts e uma no andar de cima do Nine1Nine, ao fim das cabines. As apresentações do clube e as pessoas que já ocupam um espaço têm prioridade.

| O QoS mostra | O que significa |
|---|---|
| Avance na história | Ainda faltam missões para liberar o trabalho nessa casa. |
| Fechado por enquanto | O jogo mantém as duas portas trancadas. |
| Horário a confirmar | O jogo ainda não confirmou uma entrada destrancada. |
| Prova inicial pendente | Peça a reunião na recepção do Jack ou consulte no QoS a etapa que falta. |
| Turnos disponíveis | Você pode começar na recepção. |

O histórico continua visível durante o fechamento. Quando o jogo liberar o acesso, o QoS se atualiza sozinho.

### A prova com Boobie

1. No Jack of Hearts, procure a bilheteria da frente, antes da cortina vermelha, com o caixa eletrônico à direita, ou a recepção dos fundos. Escolha **Pedir reunião com Boobie**. Lucia veste um conjunto de dançarina como no início do turno. Se faltar alguma peça, o WI tenta completar o traje e pode escolher outro conjunto do Jack. Aguarde no balcão até o fim da conversa com a recepcionista. Se a troca falhar, espere a roupa civil voltar e retome o encontro na recepção.
2. Depois da conversa no balcão, siga para a **sala de som**, indicada no mapa quando disponível. Entre a pé, fora de turno, com o telefone guardado. Deixe o centro da sala livre. Aproxime-se de Boobie e escolha **Falar com Boobie Ike**. Para desistir antes da conversa, volte a um dos balcões e escolha **Cancelar encontro**.
3. Aceite a **particular no colo**. Na cabine, Boobie fica no sofá. **X** troca o passo. A contagem regressiva mostra quanto tempo de dança falta para liberar a volta. Durante a pausa, o tempo fica parado. Enquanto aparecer **Cancelar**, o botão **A** interrompe a dança. Espere mudar para **Encerrar** e confirme a saída.
4. Se Lucia chegar antes de Boobie, aguarde na sala de som com o telefone guardado. O uniforme fica com ela durante a volta. A particular só fica salva quando os dois estão juntos e livres na sala, com o uniforme confirmado. Confirme o **Extra** quando quiser continuar. Você pode permitir um serviço desativado só para esse encontro. Após cumprir os requisitos da cena, volte ao menu principal dela e escolha **Encerrar cena**. Se houver um atalho configurado no AE, você também pode usá-lo.
5. Espere a confirmação do pagamento e a despedida. Boobie também envia um recado privado pelo Onlygram. Lucia recupera a roupa anterior. Para iniciar um turno, volte à recepção.

Se interromper a prova ou carregar um save em andamento, confira a etapa no QoS. Aguarde a restauração da roupa civil e retome em **qualquer um dos dois balcões**. Com o retorno de ambos confirmado e salvo, resta só o Extra, mesmo que o encontro tenha sido interrompido antes da próxima conversa. Se as cabines estiverem ocupadas e ninguém puder ceder o lugar, tente de novo pela recepção quando uma delas ficar livre.

Se abriu um save antigo com Lucia presa na cabine durante a particular, guarde o telefone e procure **Voltar à sala de som**. A opção exige a prova pendente, Lucia livre e os dois locais desocupados. A volta é voluntária e mantém a etapa atual. Depois, procure a recepção.

A prova libera a profissão nas três casas. Cada casa ainda depende de sua abertura e das missões da história. Se um dos balcões estiver inacessível, use o outro.

### Progressão e cachês

Uma particular registrada acrescenta um quarto de nível e um Extra concluído, meio nível. A barra mostra o progresso até o próximo nível. O excedente passa para o nível seguinte. No nível 20, a barra fica cheia e Lucia pode continuar trabalhando. O progresso é comum aos três clubes.

Com as bases de fábrica de **US$ 500** pela particular e **US$ 1.000** pelo Extra, estes são os cachês de cada faixa.

| Níveis | Faixa | Parcela da base | Particular | Extra |
|---|---|---:|---:|---:|
| 1 a 5 | Amadora | 75% | US$ 375 | US$ 750 |
| 6 a 10 | Iniciante | 100% | US$ 500 | US$ 1.000 |
| 11 a 15 | Profissional | 150% | US$ 750 | US$ 1.500 |
| 16 a 20 | Especialista | 200% | US$ 1.000 | US$ 2.000 |

O preço exibido na oferta vale até o fim daquele atendimento. A nova faixa vale já na próxima proposta, mesmo com uma avaliação pendente. Nos níveis 6, 11 e 16, Boobie envia uma convocação para um Extra na mesma sala. Em qualquer recepção do Jack, escolha a avaliação. Lucia veste o uniforme primeiro. Espere a conversa com a recepcionista terminar e siga para a sala de som. Você também pode escolher um turno e deixar a avaliação para depois. As avaliações ficam em ordem de chegada. Prova e avaliações têm pagamento próprio na conclusão e ficam fora do progresso, das estatísticas de turno, das gorjetas e do limite de atendimentos.

### Clientes e tempo confirmado

Cada cliente reage de uma forma. Em **Flerte**, termine uma conversa, um abraço ou um beijo para melhorar a receptividade. Havendo espaço seguro e suporte do AE, **Mais flertes** oferece **Dançar a dois**. Só abrir o menu não conta. Uma recusa diminui a receptividade. Espere o intervalo da recusa antes de tentar outra proposta. Cada minuto confirmado na barra ou dançando com as garotas também ajuda com os clientes aptos presentes. Os flertes não rendem dinheiro.

Por padrão, a particular rende o cachê uma única vez aos **45 segundos confirmados** e pode continuar até você encerrá-la. O Extra exige encerramento voluntário e os requisitos de `MinExtraSeconds` e `RequireClimax` quando ativados. A pausa para fotos mantém a cena e interrompe a contagem do tempo ativo. Encerrar antes do mínimo não conclui o serviço. Se o menu do mesmo cliente voltar, você pode fazer outra oferta ou usar **B** para sair.

As gorjetas dependem do tempo de dança confirmado na pista, com as garotas, na barra ou na particular. **Gorjetas na pista** controla a pista e a dança com as garotas. Cada atendimento registrado entra no histórico. Um mesmo cliente conta uma vez por turno. Se o pagamento ficar sem confirmação, confira a carteira.

### Limite e descanso

Lucia fica exausta ao atingir **quatro particulares ou dois Extras**, o que acontecer primeiro, somando todos os turnos e clubes. Por exemplo, depois de três particulares e um Extra, qualquer um dos dois serviços encerra a cota. O flerte continua disponível. Particulares, Extras comuns e gorjetas ficam suspensos até o descanso.

**A cota volta oito horas de jogo após o último atendimento, com o turno encerrado.** Se o último foi às 23h, você pode voltar a atender às 7h do dia seguinte. Se o turno ainda estiver aberto às 7h, encerre-o e aguarde Lucia recuperar a roupa civil. Dormir, cumprir missões ou simplesmente deixar o tempo passar têm o mesmo efeito sobre o prazo.

Cada particular conta quando atinge o tempo combinado. Cada Extra conta quando você o encerra com os requisitos cumpridos. Mesmo com cota parcial, o último atendimento reinicia as oito horas. Continuar na cabine, receber gorjetas, flertar, fazer a prova ou uma avaliação não altera esse horário. Trocar de clube, reabrir o turno e passar da meia-noite preservam a contagem.

Quando Lucia atinge o limite, o aviso **Lucia está exausta. Chega de atendimentos por enquanto!** aparece uma vez, assim que a tela estiver livre de recibos, diálogos e outras interações. O QoS lembra que ela precisa de algumas horas de descanso. Se o relógio estiver indisponível ao concluir o atendimento, a contagem começa na primeira leitura válida. Ao terminar a espera, volte ao modo livre com Lucia e guarde o telefone para ver o aviso **Lucia já pode voltar a trabalhar nos clubes. A cota foi renovada.** Uma cota parcial volta sem aviso.

**Guarde uma partida anterior em outro espaço antes de salvar na 0.6.0.** A migração do formato WIJ2 para WIJ3 renova a cota anterior uma única vez. Nível, avaliações, recados, ajustes, ganhos e recuperação da roupa permanecem. Para voltar à versão antiga, use a cópia anterior da partida. O instalador não converte saves.

### Abertura do Extra

O AE escolhe uma aproximação compatível com a dupla no piso, como beijo, abraço ou carícia. Depois, escolha a continuação no menu. **Favoritos** permite guardar uma escolha e reproduzi-la desde o início. As séries seguem a ordem do pacote. O modo automático avança por categoria e você pode voltar à escolha manual.

Se faltar uma abertura compatível, o Extra fica indisponível ou a tentativa é interrompida, conforme a etapa. O WI preserva os ganhos anteriores e não conta esse Extra nem paga o cachê. Confira os pacotes no gerenciador do AE com o jogo fechado. Os tempos abaixo valem para os gestos solicitados separadamente.

### Ajustar abraço e beijo

Em uma instalação nova, o abraço dura 5 s e o beijo, 6 s. Se quiser experimentar esses tempos depois de importar os ajustes, feche o jogo e edite as duas linhas existentes na seção `[Scenes]` de `WorkIssues/WorkIssues.ini` no destino dos plugins. Não duplique as chaves.

```ini
HugSeconds=5
KissSeconds=6
```

Cada opção aceita segundos inteiros de 1 a 60. Para voltar ao ritmo da 0.5.0, use 4 no abraço e 5 no beijo. O tempo mede o contato confirmado pelo AE. A saída gradual e a espera para soltar o botão ocorrem depois. Use A para cancelar antes do fim. Quando o menu do cliente reaparecer, solte o botão antes da próxima escolha. Essas opções não alteram o TMHT.

### Pausa, uniforme e interações no Jack

Durante o Extra, abra o menu de pausa do jogo e use **Voltar** para retomar a cena. Solte o botão antes da próxima escolha. O intervalo em pausa fica fora do tempo de atendimento e não gera pagamento nem consome a cota. A troca de personagem ou de partida, a perda do cliente e situações de perigo ainda podem interromper o atendimento.

Nas particulares da prova e do turno, o contador silencioso no canto superior esquerdo mostra quanto tempo de dança ainda falta. Na prova, aguarde a opção de voltar à sala de som. No turno, siga a legenda para encerrar ou continuar a dança.

O WI dá preferência a um uniforme diferente do último que Lucia vestiu. A variedade depende dos conjuntos completos disponíveis e da última escolha gravada na partida. Se apenas um conjunto servir, ele pode se repetir.

**Interações no Jack of Hearts.** Durante um turno, o WI tenta evitar o convite de uma dançarina que venha até Lucia. Outras interações do jogo com essa mesma dançarina também podem ficar indisponíveis enquanto ela estiver perto. O WI libera o bloqueio que aplicou quando elas se afastam, começa um atendimento ou o turno termina.

### Controles e fim do turno

O AE exibe os controles das cenas. Siga a legenda de A para cancelar ou encerrar uma dança. X troca o passo. Para terminar o Extra, volte ao menu principal da cena e escolha **Encerrar cena**. Se houver um atalho configurado no AE, você também pode usá-lo.

Encerre o turno na recepção ou saindo do clube. A troca de protagonista também encerra o turno. Aguarde a roupa civil de Lucia voltar por completo antes de pedir outro turno ou reunião. A recuperação continua mesmo fora do clube. Em caso de falha, conserve o save e o backup.

O WI usa combinações de peças das dançarinas, sem precisar encontrar uma delas. Primeiro veste o novo conjunto. Só retira as peças anteriores que ainda sobrarem depois de conferir a cobertura. Se a troca falhar, o turno não começa. O WI tenta repor a roupa salva mesmo quando o jogo informa que Lucia está sem peças de roupa.

Se o aviso pedir para escolher uma roupa, use o guarda-roupa do jogo. Vista uma blusa e calça ou um vestido diferente do que estava usando quando recebeu o aviso, sem peças do clube. Volte ao jogo livre com Lucia, solte os botões e confirme **Manter esta roupa**. Se a opção não aparecer, espere o jogo terminar de carregar a roupa e escolha outro conjunto. Se a roupa original voltar por completo, a confirmação é automática. Depois faça um novo pedido na recepção.

Se aparecer o aviso de **top do clube**, a cópia antiga pode já estar incompleta. Use o guarda-roupa do jogo para vestir Lucia com uma blusa e calça ou um vestido, sem peças do uniforme. Volte ao jogo livre e aguarde a confirmação da roupa antes de procurar a recepção. O WI preserva a escolha e libera o próximo pedido automaticamente. Peças ausentes da cópia antiga não podem ser reconstruídas pelo WI.

O arquivo `WorkIssues/WorkIssues.ini` ao lado do módulo permite ajustar idioma, tempos e pagamentos. Reabra o jogo para aplicar mudanças.
