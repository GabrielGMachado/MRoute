## Banco: tabelas que já existem, mudanças no ar, listas grandes

`database: postgres` cria e muda as tabelas sozinho. Em produção: `build/bin/app -migrate`, e só depois a versão nova. A migração não para a API: a versão
de antes continua lendo e gravando enquanto o banco muda. Nenhum dado é apagado: a coluna de um campo que saiu do código fica lá, sem uso. Um registro
com o que a versão de antes não conhece (`status: "private"`, que só a nova tem, um `private` ligado que ela nem tem, ou um campo que nela é obrigatório e está
vazio) não aparece nela; pedido pelo id, é 503, e quem repete chega à nova. Em um `!Ban.exists(...)`, ou em um limite, ele conta. Se ela reinicia, sobe assim
mesmo, e o `-migrate` dela não desfaz nada. Para voltar de vez a uma versão, compile-a de novo. Uma tarefa com um parâmetro
que ela não tem espera a nova. **Uma regra nova sobre o que já existia** (um `forbid`, um `visible if`, `allow auth: !suspended`) só vale na versão nova: até a de antes sair do
ar, ela responde como antes. O `-migrate` avisa; se não dá para esperar, pare a de antes primeiro.

### Mudar um campo

- **Nome**: diga o nome antigo com `column`, e nada se perde: `title: string(1..80) column "name"`. O mesmo para uma entidade: `entity Article table
  "blog_post"`. Trocar o nome sem dizer isso para a migração, que mostra as duas saídas; se o campo é mesmo novo, `-migrate -new blog.Post.title`.
- **Novo e obrigatório**: precisa de um valor padrão, que vale também para os registros de antes: `stock: int = 0`.
- **Opcional que vira obrigatório**: precisa de um padrão, e de duas publicações: primeiro uma versão que sempre grava o campo, depois a que tira o `?`.
- **Tipo**: crie outro campo, com outro nome, e copie os valores antes de publicar. Um campo que decide quem vê ou quem entra (`closed: bool` vira `state`,
  um nível, ou uma entidade `Ban`) para a migração enquanto houver registro com ele marcado: sem copiar, o que era fechado reabriria. Publique uma versão
  com os dois, copie, e só depois tire o antigo; ou diga que não é troca, com `-new app.Post.state`. O mesmo para uma entidade que tinha saído do código e
  volta: os registros de antes apareceriam com as regras de agora. **Valor de uma lista** (`"draft"` vira `"rascunho"`): a
  migração diz o `UPDATE` que falta.
- **`unique` novo**: se já há repetidos, a migração para e diz quais. Com `when`, `unique (venueId, day) when status == "approved" else DayTaken`, quem confere é a
  gravação: a migração passa, os repetidos de antes ficam como estão, e nenhum outro entra.
- **Limite novo**: `forbid create: Shortlist.count({ ownerId, closed: false }) >= 3 else 409 TooMany` só olha quem cria. Um `require` com a mesma conta recusaria
  também qualquer mudança nos registros de quem já passou do limite.
- **Menos aperto** (tirar um `unique`, trocar para `cascade`): já vale para a versão de antes assim que o `-migrate` acaba.

### Um Postgres que já tem tabelas

`mroute import postgres://usuario:senha@servidor/banco` escreve as entidades em `src/tabelas.mroute` (ou em uma pasta, com `--module loja`). A MRoute não muda essas tabelas nunca: ao
subir, confere que elas são como está escrito e, se falta algo, para e diz o comando. As entidades sem `table` ela cria ao lado. Ninguém vê nem grava nada
até haver `allow`, e a senha e os tokens já vêm com `secret`: confira.

```mroute src/tabelas.mroute
entity Customer table "customers" {
  id: int column "customer_id"                 // 1, 2, 3...: o banco conta. No JSON é um número
  fullName: string(..80)                       // coluna full_name: só o que foge disso precisa de `column`
  isVip: bool column "isVip" = false
  credit: money = 0                            // em uma coluna numeric(10,2), 12.34 chega como 1234
  createdAt: time = now()                      // timestamp sem fuso é lido como UTC

  allow read, write: anyone
}

entity Country table "countries" {
  id: string(2..2)                             // um texto que quem cria escolhe; repetido, 409 CountryTaken
  name: string(1..80)

  allow read, write: anyone
}

entity Visit table "visits" {
  id: string column "customer_id, country_id"  // a chave são as duas juntas: o id fica "12_BR"
  customerId: id(Customer) cascade
  countryId: id(Country)
  times: int = 1

  allow read, write: anyone
}
```

No Supabase, tudo aponta para `auth.users`, que é de outro dono: o `import` liga as tabelas à sua `profiles`, que tem a mesma chave. O que um gatilho recusa vira resposta com `raises`, e uma
consulta que as buscas não dizem se escreve em SQL: `mroute guide sql`.

`id: int` e `id: string(..40)` servem também em um projeto novo, quando o pedido quer ids assim. `mroute test --postgres URL` testa em uma cópia vazia das
tabelas de verdade. Outro programa pode gravar ao mesmo tempo, mas os `require` e `unique ... when` só valem para o que passa pela MRoute.

### Listas grandes

`...page` conta tudo e pula os primeiros. Para "carregar mais", ou quando o pedido fala em cursor, `page` com `cursor` continua de onde a outra parou, sem pular nem
repetir ninguém, e a página mil custa o mesmo que a primeira. A saída tem a lista e um `string?`, nulo no fim; o cursor é um texto fechado, só para mandar de volta.

```mroute src/listas.mroute
route GET /customers?{ limit: int(1..100) = 20, cursor?: string(1..1000) }
  if public -> 200 { customers: [Customer], nextCursor: string? }
  = Customer.page({}, { ...query, orderBy: createdAt.desc })

// Com outros nomes, monte a resposta.
route GET /v2/customers?{ page_size: int(1..100) = 20, after?: string(1..1000) }
  if public -> 200 { data: [Customer], has_more: bool, next: string? } {
  let p = Customer.page({}, { limit: query.page_size, cursor: query.after, orderBy: [credit.desc, fullName.asc] })
  return { data: p.items, has_more: p.next != null, next: p.next }
}
```

Um cursor que não vale responde 400 `InvalidCursor`. A ordem é por campos do próprio registro, e `index (createdAt)` a acelera.
