## Testes: pessoas, relógio, chamadas juntas

- `let ana = person("Ana")` cria um usuário novo a cada vez, sem passar pelo cadastro; use `ana.id` e `ana.email`, ou escolha os campos:
  `person("Ana", { role: "support", password: "uma senha" })`. Cada teste começa com o banco vazio.
- `as ana`, `as admin` (uma pessoa com esse papel), `as sessao.token` (o que o login devolveu), `as nobody` (sem token). Vale até o próximo `as`, também em rota pública.
- Cada chamada diz o status e, se quiser, o erro: `POST /tasks {} -> 400 ValidationFailed`. Com `let x = GET ... -> 200`, `x` tem o tipo da resposta; dentro de uma
  conta, use parênteses: `expect (GET /tasks -> 200).total == 0`. O corpo e o caminho aceitam contas:
  `POST /events { startsAt: now() + hours(25) } -> 201`, `GET /report?from={today()}&city={"São Paulo"} -> 200`.
  De um JSON solto, como o corpo que um serviço recebeu, `text(sent[0].body.key)` ou `sent[0].body.key as string`. Os cookies que a API manda voltam sozinhos nas chamadas seguintes.
  Em um erro, `let e = POST /x {} -> 409`, `e` é o corpo: `expect e.error.missing[0] == "a"`.
  Para um id que não existe, um UUID qualquer: `GET /tasks/0190a5d4-0000-7000-8000-000000000000 -> 404`.
- `expect` recebe um bool e, na falha, mostra os valores. Respostas se comparam inteiras: `expect b == a`, `expect l.tasks == [a, b]`,
  `expect c == { ...a, status: "done" }`. Em um teste não precisa de `?.` nem `??`.
- O relógio começa ao meio-dia (UTC) e só anda com `wait hours(24)`, mais um microssegundo por chamada. Ao conferir um prazo exato, deixe um segundo de folga.
- `together 10 POST /x { ... } -> 201: 1, 409 Full: 9` faz chamadas ao mesmo tempo, e o status sem número é o de todas as outras:
  `-> 201`, ou `-> 201: 1, 409`. `` together 10 i => as person(`P${i}`) POST /x { n: i } -> 201 `` muda cada uma, e quem a faz;
  `together { as ana POST /x/{x.id}/approve  as bia POST /x/{x.id}/reject } -> 200: 1, 409: 1` mistura rotas.
- `POST /x { ... } headers { "X-Id": "1" } -> 201` manda cabeçalhos, e `header("Location")` é o da última resposta. Um arquivo é `sampleFile("foto.png")`.
- Um preparo que se repete vira uma `fn` com chamadas, que só existe para os testes: `fn project(owner: User, name: string) { as owner  return POST /projects { name, slug: lower(name) } -> 201 }`,
  e depois `let p = project(ana, "Horta")`. O `as` de dentro dela não sai dela.
- `mroute test` mostra tudo o que falhou; em um 404 ou 403, a linha `allow` ou `forbid` que decidiu. No fim, diz que rotas nenhum teste chama, e refaz cada chamada como uma pessoa sem ligação
  com nada: se ela conseguiu algo que o pedido não quer, falta uma regra. `mroute test --only horta` roda só os testes com essa palavra no nome, e `mroute test --postgres` repete tudo em um esquema
  novo do banco de `DATABASE_URL` (ou `--postgres URL`), sem tocar no que há nele.
- `mroute attack` parte das chamadas dos testes e faz milhares de outras, como quem quer quebrar a API: sem token, com token falso, valores estranhos em cada campo e em cada pedaço do endereço, campos que
  a rota não pede, corpos malfeitos, a mesma chamada oito vezes juntas. Diz a menor chamada que causou um erro 500, derrubou o servidor, entrou sem provar quem é ou demorou mais de 1 s. Vale rodar
  antes de publicar, e sempre que houver uma `extern fn`: o que é escrito à mão é o que a linguagem não confere. Aceita `--only` e `--postgres`.
