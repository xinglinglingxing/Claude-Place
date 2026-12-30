# Level Cleaner (Geode 6.2.0, Geometry Dash 2.2091, Windows)

> Ainda **não foi compilado nem testado no jogo**. Teste primeiro com 1 ou 2 níveis sem importância.

## Antes do primeiro teste
Feche o jogo e copie à mão `CCGameManager.dat` e `CCLocalLevels.dat` para outra pasta.
(Windows: `%LOCALAPPDATA%\GeometryDash`)

## Compilar no PC
1. Instale Git, CMake e o compilador (Windows: Visual Studio com "Desktop C++").
2. Instale o Geode CLI, depois: `geode sdk install` e `geode sdk install-binaries`.
3. Nesta pasta: `geode build`.
4. O arquivo `.geode` aparece em `build/`. Copie para a pasta `geode/mods` do jogo.

## Compilar sem instalar nada (GitHub Actions)
Envie esta pasta (incluindo `.github`) para um repositório. Na aba **Actions**,
baixe o artefato `level-cleaner` ao terminar.

## Uso
Menu **Create** > botão **Level Cleaner** > digite parte do nome > **Search Levels**.

## O que conta como cópia
- O mesmo ID salvo em níveis baixados, diários e gauntlets.
- Cópias no editor cujo "ID original" é esse nível **e** o conteúdo é idêntico.
- Níveis com o mesmo nome e IDs diferentes aparecem separados.
- Níveis de "My Levels" sem ligação aparecem como MY LEVELS e só são apagados se marcados um a um.
- Cópias editadas, publicadas ou que não dá para verificar são **mantidas**
  (mude em "Delete edited copies too").

## Recuperação
- **Undo Last**: devolve a última exclusão enquanto o jogo estiver aberto.
  Devolve o objeto do nível; outros registros que o jogo apague junto podem não voltar.
- **Backups**: ficam na pasta de dados do mod, em `backups/`. Para restaurar, feche o jogo
  e copie os dois `.dat` de volta. Isso também desfaz o progresso feito depois do backup.

## Espaço
Apagar níveis reduz o arquivo de salvamento. Músicas e efeitos baixados não são apagados,
e costumam ocupar mais espaço. Os backups também ocupam espaço (ajuste "Backups to keep").

## Roteiro de teste
1. Buscar em maiúsculas e minúsculas. 2. Excluir um nível e reiniciar o jogo.
3. Clonar um nível baixado e excluir: a cópia deve ir junto. 4. Editar a cópia: deve ser mantida.
5. Testar Undo Last e um favorito.
