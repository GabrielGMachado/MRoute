# Guia da MRoute

MRoute é uma linguagem para APIs: o compilador confere tudo e gera um servidor em Go. Parece TypeScript, mas é menor, e nenhum modelo foi treinado com ela: siga o exemplo, não o hábito.

O pedido manda: use os nomes, os status e os formatos dele, e não invente regra que ele não tem, como um tamanho mínimo de senha.

1. `src/app.mroute` já tem cadastro, login e perfil: mude ali só o que o pedido muda, como os papéis. Escreva o resto de uma vez em um arquivo novo, `src/api.mroute`: entidades com as regras, rotas, e testes do que é decisão. O que está em `src/` se enxerga, sem importar nada.
2. `mroute test` confere, mostra cada erro com a correção, roda os testes e diz o que qualquer pessoa consegue fazer. Os testes chamam as rotas como um cliente, e em memória elas respondem como no Postgres, também com muitas chamadas juntas: não precisa subir o servidor, nem de curl.
3. Passou, e nada na lista contraria o pedido: acabou. (Se quiser ver no banco, `DATABASE_URL=... mroute test --postgres`, que não toca no que há nele. `mroute run` sobe a API só para esta máquina; para publicar, `mroute build`, e com `DATABASE_URL` e `AUTH_SECRET` definidas, `build/bin/NOME -migrate` e `build/bin/NOME`.)

Esta página basta para começar a escrever. Ficaram de fora estes assuntos, para ler só se o pedido fala deles, com `mroute guide NOME`: `http` (cabeçalhos, cookies, CORS, cache, variáveis de ambiente, outro corpo de erro, 422), `json` (JSON livre, mapas, uniões), `formatos` (texto, HTML, XML, CSV, formulário), `arquivos`, `tarefas` (hora marcada, depois da resposta, cobrança), `servicos` (chamar outra API, webhook, e-mail), `aovivo` (chat, SSE, WebSocket), `entrar` (Google, GitHub, chave de API, `Idempotency-Key`), `legado` (um Postgres que já tem tabelas, mudar um campo no ar, cursor), `sql` (uma consulta escrita à mão, um erro que o banco levanta), `receitas` (tentativas de senha, link público, convite, encerrar conta, fila, campeão e classificação), `modulos` (projeto grande, importar um OpenAPI), `publicar` (Docker, Fly, variáveis do servidor), `go` (Go, C e C++). Travou em outra coisa: `mroute guide PALAVRA` acha os trechos, como em `mroute guide together`.

## Exemplo

O que o `mroute new` deixa pronto:

```mroute src/app.mroute
app tarefas {
  roles: [admin, member]            // os papéis que existem; vêm no token
  identity: User                    // quem faz login: auth.id é id(User). Sem login no projeto, tire esta linha e a de cima
  database: postgres                // sem DATABASE_URL, `mroute run` guarda em memória
}

entity User {
  name: string(1..80) public        // pode aparecer para qualquer pessoa
  email: email unique               // repetido: 409 EmailTaken
  passwordHash: string secret       // nunca sai
  role: Role = "member"
  createdAt: time = now()

  allow read, update: id == auth.id
  allow create: public
  allow read, write: admin
}

type Session { token: string, user: User }

route POST /signup { name: User.name, email: User.email, password: string(8..200) } if public -> 201 Session {
  rate: 20/minute
  let user = User.create({ ...input, passwordHash: hashPassword(input.password) })
  return { token: issueToken(user.id, user.role), user }
}

route POST /login { email: email, password: string(1..200) } if public -> 200 Session {
  rate: 20/minute
  let user = User.all.find({ email: input.email }) else fail 401 InvalidCredentials
  if (!checkPassword(input.password, user.passwordHash)) fail 401 InvalidCredentials
  return { token: issueToken(user.id, user.role), user: reveal(user) }
}

route GET /me -> 200 User = User.get(auth.id)
```

O que se escreve:

```mroute src/api.mroute
entity Project {
  name: string(1..80)
  slug: string(3..40, /^[a-z0-9-]+$/) unique
  ownerId: id(User) = auth.id
  createdAt: time = now()
  open: int => Task.all.count({ projectId: id, doneAt: null })   // `=>`: calculado a cada leitura, e sai na resposta

  allow read: ownerId == auth.id || Member.exists({ projectId: id, userId: auth.id })
  allow create: authenticated
  allow update, delete: ownerId == auth.id
}

entity Member {
  projectId: id(Project) cascade    // some junto com o projeto
  userId: id(User)
  unique (projectId, userId) else AlreadyMember
  allow read: project.canRead       // projectId dá também `project`, o registro
  allow write: project.canUpdate    // write = create, update e delete
}

entity Task {
  projectId: id(Project) cascade
  title: string(1..200)
  assigneeId: id(User)?
  due: date?
  doneAt: time?
  status: "open" | "late" | "done" => doneAt != null ? "done" : due < today() ? "late" : "open"

  require assigneeId == null || Member.exists({ projectId, userId: assigneeId }) else 409 NotMember
  forbid update: doneAt != null else 409 AlreadyDone
  allow read, write: project.canRead
}

route POST /projects Project { name, slug } -> 201 Project = Project.create(input)

route GET /projects?{ q?: string(1..50), ...page } -> 200 { projects: [Project], total: int }
  = Project.page(p => search(p.name, query.q), { ...query, orderBy: createdAt.desc })

route POST /projects/{project: Project}/members { email: email } if project.canUpdate -> 201 Member {
  let user = User.all.find({ email: input.email }) else fail 404 UserNotFound
  return Member.create({ projectId: project.id, userId: user.id })
}

route POST /projects/{project: Project}/tasks Task { title, assigneeId?, due? } -> 201 Task
  = Task.create({ ...input, projectId: project.id })

route GET /projects/{project: Project}/tasks?{ status?: Task.status, q?: string(1..50), ...page }
  -> 200 { tasks: [Task { ...Task, assignee: User { id, name }? = assignee }], total: int }
  = Task.page(t => t.projectId == project.id && t.status == query.status && search(t.title, query.q),  // o que não veio não filtra
    { ...query, orderBy: [due.asc, title.asc] })

route PATCH /tasks/{task: Task} Task { title?, assigneeId?, due? } -> 200 Task = task.update(input)
route POST /tasks/{task: Task}/finish -> 200 Task = task.update({ doneAt: now() })
route DELETE /projects/{project: Project} -> 204 = project.delete()

test "quem não participa nem sabe que existe" {
  let ana = person("Ana")
  let bia = person("Bia")
  as ana
  let p = POST /projects { name: "Horta", slug: "horta" } -> 201
  let t = POST /projects/{p.id}/tasks { title: "Regar", due: today() } -> 201
  PATCH /tasks/{t.id} { assigneeId: bia.id } -> 409 NotMember
  as bia
  POST /tasks/{t.id}/finish -> 404
  as ana
  POST /projects/{p.id}/members { email: bia.email } -> 201
  as bia
  POST /projects/{p.id}/members { email: ana.email } -> 403
  expect (GET /projects -> 200).projects[0].open == 1
  expect (POST /tasks/{t.id}/finish -> 200).status == "done"
  POST /tasks/{t.id}/finish -> 409 AlreadyDone
  let l = GET /projects/{p.id}/tasks?status=done -> 200
  expect l.total == 1 && l.tasks[0].title == "Regar" && l.tasks[0].assignee == null
}
```

## Rotas

`route MÉTODO /caminho?{ query } corpo if quem -> status Tipo = conta`, ou `{ comandos }` no lugar de `= conta`.

- Sem `if`, a rota pede login. `if public` abre a todos (e ali `auth.id` pode ser nulo); também `if admin`, `if admin || staff`, `if project.canUpdate`. Quem não atende recebe 403; sem token, 401.
- No caminho, `{task: Task}` busca o registro que quem chama pode ver, ou 404 `TaskNotFound`; `{post: Post.slug}` busca por um campo único. `{code: string}` e `{id: id(Task)}` só leem o valor.
- Corpo: em `Task { title, due?, extra: int }`, os campos sem tipo têm o da entidade. `campo?` pode não vir, e `n: int = 1` tem padrão. Em PATCH, o que não veio não muda, e null apaga, se o campo aceita nulo.
- Query: o parâmetro opcional que não veio tira do filtro, de objeto ou de função, a comparação em que está, sem você testar se é nulo: `t => t.due >= query.from && (t.homeId == query.team || t.awayId == query.team)`. Paginação: `...page` traz `limit` (20, até 100) e `offset`. `status?: [Task.status]` aceita vários.
- Resposta: `-> 204` não tem corpo. Em `-> 201 Task, 200 Task`, `return 200 x` escolhe o segundo. `Task { id, title }` só tem os campos escritos; `Task { ...Task, owner: User { id, name } = owner, notes: [Note { id, text }] = Note.list({ taskId: id }) }`, todos, e mais registros ligados, listas e contas. `type Card of Task { ... }` dá nome a isso, e basta devolver o registro, ou uma lista deles. Para somar algo feito na rota, `-> 200 { ...Card, extra: int }`, com `return { ...task, extra }`.
- Erros: `fail 409 Nome`, `fail 409 Nome "a frase"`, `x else fail 404 Nome`; na mesma rota, um nome tem um status só. O corpo é `{ "error": { "code": "Nome", "message", "fields", "requestId" } }`. Se o pedido diz o nome e o formato dos erros, um cabeçalho em um deles, o maior corpo, onde vai a sessão ou como saem as horas, cada coisa é uma linha no bloco `app`: leia `mroute guide http` antes de escrever.
- No começo do bloco, só se precisar: `rate: 5/minute`, `cache: minutes(5)`, `headers: { ... }`, e `writes: true` em um GET que grava.

## Entidades

- Tipos: `string(1..80)`, `string(3..40, /^[a-z]+$/)`, `int(0..100)`, `int(0..)`, `float`, `bool`, `money` (centavos, a partir de zero), `time` (instante), `date` (dia), `month` (`"2026-01"`), `email`, `url`, `"a" | "b"`, `Role`, `id(User)`, `[string(1..30)](0..5)` (no corpo, uma lista sem limite para em 10 mil); com `?`, pode ser nulo. `Task.title` é o tipo do campo. Fora das entidades, `type Linha { a: int, b?: string }`, `const prazo = days(7)`.
- Todo registro já tem `id`, um UUID; se o pedido quer números, `id: int`. Padrões: `= 0`, `= now() + days(14)`, `= today()`, `= auth.id`, `= randomCode()`, `= autoincrement()` (1, 2, 3...); `updatedAt: time = now() onUpdate`.
- Depois do tipo: `unique` (ou `unique else Nome`), `secret`, `hidden` (só sai onde um tipo o escreve), `public`, `visible if ownerId == auth.id` (some para os outros), `writable if userId == auth.id` (só ela escolhe o valor, ao criar e ao mudar), `cascade`, ou `setNull` em `id(X)?`. Sem eles, apagar quem é apontado dá 409 `InUse`.
- `campo: tipo => conta` nunca fica velho, e vale em filtro, regra, corpo e resposta, também em `{ ...task, extra }`: use para situação, contagem, total e nome de quem é ligado, em vez de guardar. Se ele não deve sair, termine com `hidden`, ou, se é só de alguns, com `visible if ...`.
- `unique (a, b) else Nome`; só para alguns, `unique (userId) when status == "open" else AlreadyOpen`; períodos que não se cruzam (um pode começar quando o outro acaba), `unique (roomId, startsAt..endsAt) when status == "booked" else TimeTaken`.
- `require condição else 409 Nome` vale no fim de toda gravação, também com muitas ao mesmo tempo: estoque, lotação, saldo. O próprio registro já conta: `require Member.count({ teamId }) <= 10`.

## Quem pode

- `allow read, update: condição`, uma por linha: basta uma deixar, e o resto é proibido. Quem não pode ver recebe 404; quem vê e não pode mudar, 403. Entidade sem `allow` e sem ligação com uma pessoa, como um catálogo, depende só do `if` da rota; com ligação, é fechada, e só `.all` a alcança.
- A condição usa campos, `auth.id`, papéis (`admin`), `authenticated`, `public`, ligações (`task.project.ownerId`), `project.canRead`, `.canUpdate`, `.canDelete`, `Outra.exists({ ... })` e `Outra.find({ ... })?.role == "boss"`. A que se repete ganha nome: `fn over(e: Event) -> bool { return e.canceled || e.startsAt <= now() }`, e vira `over(self)` na regra e `over(e)` em um filtro.
- O que impede uma mudança fica na entidade, com o próprio erro, e olha o registro como estava antes: `forbid update, delete: status == "paid" else 409 AlreadyPaid`; um limite, `forbid create: Member.count({ teamId }) >= 10 else 409 TeamFull`. `canUpdate` já conta com o `forbid`: a rota que quer esse 409 não usa `if x.canUpdate`, que daria 403. `updateMany` pula os proibidos, e só `.all` passa por cima. Vale também para o que some em cascata; só `forbid delete: board.closed`, no cartão, não segura o quadro de uma pessoa só (`allow write: ownerId == auth.id`), que foi quem o fechou.
- O id que vem do cliente já é conferido: 404 se quem chama não pode ver o registro. Guarde a ligação em um campo, `roomId: id(Room)`, e não dentro de um objeto, que ninguém confere.
- Passar um registro a outra pessoa é `idea.update({ ownerId: user.id })`, escrito na rota. Uma recusa antes da gravação, como `if (idea.sentAt != null) fail 409 AlreadySent`, só chega a quem poderia gravar: os outros recebem 403.
- O que quem chama pode não ver, como `customer.name` ou o que veio de `.all`, não sai na resposta sem você dizer que pode: `public` no campo, ou `reveal(customer.name)`, na rota ou no campo calculado, se a rota ou a regra daqui já basta. Contas sobre isso, como uma contagem, saem. Quando quem decide não vê tudo, a rota lê por fora da regra, confere e diz o que mostra:

```
route POST /requests/{requestId: id(Request)}/approve if manager -> 200 Request {   // o gerente não vê rascunhos, e o pedido quer 409, não 404
  let request = Request.all.get(requestId)
  if (request.status != "sent") fail 409 NotSent
  return reveal(Request.all.update(request.id, { status: "approved", decidedById: auth.id }))
}
```

## Banco

```
Task.create({ ... })   Task.get(id)   task.update({ ... })   task.delete()                seguem as regras: 404 ou 403
Task.list(f, { limit: 50, orderBy: due.asc })                                             só o que quem chama pode ver; sem limit, tudo
Task.page(f, { ...query, orderBy: [a.asc, b.desc] })                                      { items, total }, só o que quem chama pode ver; na saída, items toma o nome da lista
Task.updateMany(f, { done: true })   Task.updateMany(f, t => { n: t.n + 1 })   Task.deleteMany(f)
Task.upsert({ chave única }, { campos })                                                  cria ou, se já existe, muda; sem campos, só cria se não há
Task.readable.find(f)   .exists(f)   .count(f)   .sum(points, f)   .max(due, f)           Task?, bool, int, 0 sem registros, nulo
Task.all.find(f)   Task.all.create({ ... })   Task.all.update(id, { ... })                qualquer uma, por cima das regras
Task.select({ status, n: count(), pontos: sum(points) }, f)                               uma linha por status
```

- `find`, `exists`, `count` e `sum` pedem a escolha, porque o resultado muda: `.readable`, o que quem chama pode ver, ou `.all`, tudo. Com `userId: auth.id` no filtro, não precisa; em uma regra (`allow`, `forbid`, `require`), vai sem escolha, e contam todos.
- Tudo o que escolhe registros vai no filtro; depois dele, só `limit`, `offset` e `orderBy`. O filtro é `{ status: "open", projectId: ids }` (uma lista vale "um destes") ou `t => condição`, com `search(t.title, x)` (parte do texto, sem diferenciar maiúsculas), ligações e `Outra.all.exists({ taskId: t.id })`. `{}` são todos. `<` e `>` com nulo dão falso, e nulo é igual a nulo: comparar dois valores que podem ser nulos, em um filtro ou fora dele, pede um `if (headers.xKey == null) fail 401 NoKey` antes, ou, se nulo com nulo serve, `x ?? null`. A ordem pode ter escolha, `query.sort == "price" ? price.desc : name.asc`; sem `orderBy`, vale a de criação.

## Comandos e valores

- `let`, `var`, `if (x) { } else { }`, `if (admin) { }`, `for x, i in lista { }`, `while`, `return`, `a ? b : c`, `x ?? y`, `x?.y`, `` `${x} itens` ``, `let { a, b } = input`. Depois de `if (x == null) fail 404 Nome`, `x` não é nulo.
- `fn total(id: id(Order)) -> money { ... }` pode buscar, gravar e falhar.
- Listas: `map`, `filter`, `find`, `sum`, `any`, `all`, `includes`, `sortBy(x => x.n)`, `sortBy([points.desc, name.asc])`, `slice`, `concat`, `join`, `len(l)`, `l[0]` (pode ser nulo), `push` (em `var`). A função pode buscar no banco, que o servidor busca de uma vez, e gravar: `input.items.map(i => Line.create({ orderId: order.id, ...i }))`.
- Tempo: `now()`, `today()`, `now() + hours(24)` (`minutes`, `days`), `addMonths(d, 1)`, `date(t)` (o dia; em UTC, sem `timezone` no app), `a - b > minutes(5)`, `format(t, "dd/MM/yyyy")`.
- Texto e números: `len(s)`, `lower(s)`, `trim(s)`, `slice(s, 0, 10)`, `matches(s, /^a/)`, `text(x)`, `min`, `max`. `7 / 2` é 3.5; para `int` e `money`, `floor(total * 15 / 100)`, `round`, `ceil`; `money(x)` e `int(x)` convertem. Uma conta que pode passar do limite do campo pede a resposta: `require stock >= 0 else 409 OutOfStock`.
- `hashPassword(senha)`, `checkPassword(senha, hash)`, `issueToken(id, papel)`.

## O que o servidor já faz

Confere corpo e query (400 `ValidationFailed`, com todos os campos errados de uma vez), token (401), 404 e 405. A ordem é a da rota: quem chama, o registro do caminho, cada `fail` escrito antes de ela usar `input` ou `query`, e só então os campos. Um link revogado que responde 410 a qualquer corpo é `if (link.revoked) fail 410 gone` antes de ler `input`. Cada rota é uma transação, e muitas ao mesmo tempo dão o mesmo resultado de uma depois da outra: conferir e depois gravar é seguro, sem trava. `fail` desfaz o que a rota gravou; `save and fail 401 Nome` guarda.

## Mudar um sistema que já está no ar

Ache o lugar com `mroute context PALAVRA` (módulo, `modulo.Entidade` ou `"GET /rota"`), que mostra também quem usa. Depois da mudança, `mroute test` diz o que o `-migrate` fará com o banco que já existe, a partir do último commit, e mostra só os avisos das rotas que ela alcança.

- Trocar o nome de um campo: `title: string(1..60) column "name"`, com o nome antigo, e os dados ficam. Campo novo e obrigatório pede um padrão, que vale para os registros de antes: `role: "viewer" | "editor" = "viewer"`.
- Um limite novo é `forbid create: ... >= 3 else 409 TooMany`, e não `require`: o `require` também recusaria as mudanças de quem já passou dele.
- Abrir o `allow read` a mais gente abre também as rotas que recebem `{note: Note}` e gravam com `.all`, e aumenta as contas com `.readable`: olhe as que usam a entidade.
- Bloquear uma conta na hora, com os tokens que ela já tem: `blocked: bool = false hidden` e `allow auth: !blocked else 403 Blocked` na entidade de quem faz login. No login, `issueToken` já confere.
- O que vários módulos usam, como um histórico, é um módulo novo, com uma `export fn` que grava. A rota que mexe em vários fica em `src/app.mroute`.

## Testes

- `person("Ana", { role: "admin" })` cria alguém; `as ana`, `as admin`, `as nobody` ou `as sessao.token` vale até o próximo `as`.
- `let r = GET /x -> 200`, `POST /x { ... } -> 409 Nome`, `expect (GET /x -> 200).total == 1`. `wait days(2)` anda o relógio. `together 10 POST /x { ... } -> 201: 1, 409: 9` chama ao mesmo tempo, e `` together 10 i => as person(`P${i}`) POST /x -> 201: 3, 409: 7 ``, cada vez uma pessoa. Um preparo que se repete vira `fn loja(ana: User) { as ana  return POST /shops { ... } -> 201 }`.
- Teste quem não pode, as contas, as situações e o que disputa a mesma coisa. O que está escrito nos tipos e no `if`, o compilador garante.
