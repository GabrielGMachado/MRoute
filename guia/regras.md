## Regras: casos finos de quem pode

- Uma condição que se repete ganha nome, em uma `fn` que é uma conta só (pode ter `let` e `if (x) return y`), e vale nas regras, nos campos de `type` e nos filtros:

```
fn apart(a: id(User), b: id(User)) -> bool {
  return Block.all.exists({ fromId: a, toId: b }) || Block.all.exists({ fromId: b, toId: a })
}
forbid read, write: apart(authorId, auth.id)     // em Post, em Comment, em Event... não vê, não muda e não apaga

fn over(e: Event) -> bool { return e.canceled || e.startsAt <= now() }
forbid update: over(self)                        // em regras, `self` é o registro
```

- `forbid read: author.suspended` vence qualquer `allow`. Sozinho, ele só esconde: com `forbid read, write`, essa pessoa também não muda nem apaga.
- `forbid update, delete: stage == "won" || stage == "lost" else 409 DealClosed` responde isso a quem poderia mudar, e 403 aos outros. Para o último dono não sair,
  `forbid delete: role == "owner" && Member.count({ teamId, role: "owner" }) <= 1 else 409 LastOwner`.
- Com `allow create: Member.exists({ teamId, userId: auth.id, chief: true })`, o primeiro chefe, que é quem abre a equipe, entra com `Member.all.create`.
- `entity Nota owned by autorId { ... }` equivale a `allow read, write: autorId == auth.id`, e `create` preenche `autorId`.
- `allow auth: !suspended else 403 AccountSuspended`, uma linha só na entidade de `identity`, é conferida em toda chamada com token e em `issueToken`:
  bloquear alguém vale na hora, e token de quem não tem cadastro (ou não tem mais) é 401.
- A regra de `update` olha o registro como estava antes da mudança. Se a mudança o leva a outro lugar (`task.update({ projectId })`), é como
  criá-lo lá: precisa valer `allow create` para ele como vai ficar, ou uma linha de `allow update` de um papel ou que ligue a pessoa ao
  lugar novo, como `project.ownerId == auth.id` (`authorId == auth.id` e `authenticated` não dizem nada sobre ele); senão, 403. O `forbid
  create` de lá também vale. Lugar é toda ligação, texto, dia ou nível que alguma regra usa para achar um registro, mesmo a de outra entidade, e
  mesmo dentro de um objeto: trocar o `teamId` do próprio `Member` é entrar em outra equipe, e o `level` do próprio `Staff`, em `s.level >= level`, é subir de
  cargo. Um texto comparado com um valor escrito (`status == "draft"`) não é: o valor novo se limita com `require` ou na rota.
- O que dá poder ninguém dá a si mesmo. Se uma regra abre algo a alguém por causa de um campo, seja `Member.exists({ teamId, userId: auth.id, role: "owner" })`,
  `buyerId == auth.id && paid`, uma soma, um campo calculado ou uma `fn`, e há outra pessoa que o muda, quem ganha com ele não o escolhe: 403 ao trocar o seu
  `role`, também com o valor escrito na rota, `member.update({ role: "owner" })`, e ao criar a compra já paga. Ser dele, ou fazer parte da equipe
  (`team.canRead`, `active`), não basta: a mudança precisa valer por uma linha de quem manda, como `allow update: team.canUpdate`, ou um papel; quem cobra é um
  webhook, com `.all.update`. Vale para o prazo: quem recebeu um acesso até sexta não estica o próprio `expiresAt`. Não vale para o valor que tira (`status:
  "canceled"`), nem para o que só a própria pessoa muda, como `acceptedTerms`.
- Um limite no próprio papel vale também para o papel novo: com `allow update: Member.exists(m => m.teamId == teamId && m.userId == auth.id && (m.role == "owner" ||
  m.role == "admin" && role != "owner"))`, a admin não muda a dona, nem faz outra. Com `role == "member"`, ela muda só membros
  comuns, e não os faz admin.
- Quando a própria pessoa e outras podem mudar o registro, e o campo é escolha dela (confirmar presença, entregar a prova), diga no campo: `going: bool = true
  writable if userId == auth.id`. Aí só a condição decide quem o escolhe, ao criar e ao mudar; nem quem tem um papel passa por ela, só `.all`. Serve também
  para fechar: `price: money writable if admin`. Gravar o valor que já está lá não conta.
- Em um registro que outra pessoa criou, como um convite, quem recebe responde; quem mandou não aceita por ele. Se mais alguém muda a situação, a rota prova de que
  valor ela sai: `if (member.status != "invited") fail 409 AlreadyAnswered`, nela ou em uma `fn` de uma linha só, ou no filtro,
  `Member.find({ id, status: "invited" })`. A rota que diz as duas coisas, de quem é o passo (`if (deal.sellerId != auth.id) fail 403 NotTheSeller`) e de que
  situação ele sai, é obedecida; se falta uma e há dúvida, a resposta é 403. Dizer quem não é (`if (e.checkerId == auth.id) fail`) não diz quem é: a rota de
  aprovar pede o papel, `if director`.
- Em um registro entre duas pessoas, como um contato (`fromId`, `toId`), cada uma dá a sua parte: quem pediu já deu a dele ao criar, e só a outra aceita. A
  rota diz quem é: `if (link.toId != auth.id) fail 403 NotYou`. Um papel ao lado de "é dela" não é mando: em `courier && courierId == auth.id`, a entregadora
  ainda não aprova a própria entrega.
- Pegar o que está livre (a corrida, o chamado) põe a pessoa ali: `update({ courierId: auth.id, state: "taken" })`. Se isso já lhe mostra algo, a regra diz quem
  pode pegar: `allow update: courierId == null && courier`.
- Quem pausa e retoma o que é seu confere nas duas pontas: `/pause` também diz de onde sai, `if (plan.status != "active") fail 409 NotActive`. Senão quem ninguém
  aprovou pausa, retoma e fica ativo, e `/resume` responde 403.
- O que já foi pago, aprovado ou confirmado a própria pessoa ainda pode mudar no que não é poder: esticar a reserva, cancelar o saque. Se não pode, diga:
  `forbid update: status == "paid" else 409 AlreadyPaid`.
- O que se escolheu ao pedir vale com o que se aprovou: se a regra olha `plan: "pro"` e `status: "active"` juntos, quem pagou o `"basic"` não troca o `plan`
  depois, mesmo que o pagamento esteja em outra entidade. Troca enquanto uma pessoa ainda vai aprovar; e, com um pagamento, voltando a situação na mesma gravação: `sub.update({ plan: input.plan, status:
  "pending" })`. Com dois sins, o primeiro já prende o que ela escolheu.
- Trocar o curso, ou a casa do plano, antes de pagar é aceito. Por isso o webhook confere o que foi pago: `if (input.amount != sub.plan.price) fail 409 WrongAmount`.
- O valor de uma conta também: se o saque olha `Refund.sum(amount, { status: "ok" })`, ou `Limit.find({ status: "ok" })?.amount ?? 0`, o `amount` já aprovado não aumenta. Antes de
  aprovado, muda. Em um acordo de duas pessoas, trocar a pessoa que já disse sim pede o sim de novo: `update({ guarantorId, guarantorOk: false })`.
- Moderação: se só a rota de quem manda põe `removed: true`, a autora não o tira, nem por uma rota aberta a ela: 403. Por isso o `PATCH` da autora não recebe `removed`; se recebe, a
  linguagem não sabe quem escondeu, e avisa (`HIDE_UNDONE`). Se ela também arquiva o que é seu, são dois campos: `archived`, dela, e `removed`, da moderação.
- Se o registro aponta para o pagamento, um pagamento só serve a um: `paymentId: id(Payment) unique`. Sem isso, quem pagou uma vez usa o mesmo em outro.
- O que foi aprovado em um lugar não vai junto para outro: quem pagou um curso não troca o `courseId` da matrícula com o `paid` ligado, nem quem recebeu a oferta
  para a cozinha troca a `area` para "finance" antes de aceitar. Troca voltando a situação na mesma gravação: `update({ courseId, paid: false })`. E quem foi banido não
  apaga o próprio registro e entra de novo: `forbid delete: banned`.
- Criar também não abre: a recepção, que marca consulta para qualquer médico, não se marca como médica para ler o prontuário. Quem pode mesmo se pôr ali tem uma
  linha que o ligue ao registro, como `allow create: guestId == auth.id`. Isso olha as regras das entidades; o que só o `if` de uma rota confere, não: ponha em `allow`.
- Trocar uma ligação por um valor do pedido não entrega a ninguém o que quem troca não tem. Quem não vê `note: string visible if managerId ==
  auth.id`, ou não pode apagar, não escolhe o `managerId`: 403, também com o próprio id. E não leva a tarefa a um projeto seu se lá passaria a vê-la
  mais, ou a apagá-la. Para poder: a rota diz quem é (`update({ managerId: auth.id })`), ou escreve o campo junto (`update({ managerId, note: "" })`), ou
  confere e grava com `.all.update`. Passar algo adiante, com a troca escrita na rota (`idea.update({ ownerId:
  user.id })`), basta que ele seja de quem chama, que ela pudesse criar um igual para si e que as regras só usem o dono para dizer quem ele é; com um papel, um convite ou um `writable if` no meio, 403, e a rota que já conferiu grava com `.all.update`; em `update(input)`, com o dono vindo no corpo, vale o `allow create` com o novo dono. Para tirar do lugar antigo basta `allow
  update`: se isso só cabe a quem pode apagar, a rota pede `task.canDelete`.
- Uma recusa da rota que vem antes de gravar pela regra, como `if (post.publishedAt != null) fail 409 AlreadyPublished` e depois `post.update(...)`, só chega a
  quem a linha de `allow update` deixaria: os outros recebem 403, sem saber em que situação o registro está. 404, 401 e 403 escritos na rota ficam como estão.
- Um `forbid` que compara com `auth.id`, mesmo dentro de uma `fn`, não atinge quem está sem token. Um limite em `forbid` vale também em lote e em
  cascata; quando é a equipe inteira que some, a conta não impede.
- `allow auth` com `role == auth.role` faz a troca de papel valer na hora. Com `auth.issuedAt >= sessionsFrom`, gravar `sessionsFrom: now()`
  encerra as sessões de antes. Se outros sistemas também emitem tokens, use `forbid auth: closedAt != null else 401 AccountClosed`:
  recusa só quem está no cadastro e atende à condição, e os tokens de quem não está nele continuam valendo (só gravar o
  `auth.id` deles em um `id(User)` é que responde 401).
- `PRIVATE_DATA`: o valor veio de um campo `visible if`, de `.all`, ou de um registro que quem chama pode não ver. Ele não sai na resposta, nem dentro de
  uma conta, nem guardado em outro registro. Também não decide sozinho: `if (note.score > 5)`, um laço, uma
  regra (`amount > card.limit`, ou `Bid.max(amount, f) >= amount` com lances que nem todos veem), ou qual registro mudar, contariam algo dele. As saídas, na
  ordem: buscar com `.readable`; marcar o campo como `public`, se qualquer pessoa pode vê-lo; `reveal(x)`, se a rota já conferiu quem pode.
- Quando é preciso `reveal` em um `type`: para um campo de um registro ligado, ou lido com `.all`, que a pessoa pode não poder ver, e que o pedido manda
  mostrar, como o título do anúncio em uma conversa: `anuncio: string = reveal(listing.title)`. Também para um registro ligado que segue o mesmo
  dono, como os times de um jogo, `casa: TeamRef = reveal(home)`: o compilador não sabe que os dois são do mesmo campeonato. Não é preciso para o `id`, para campos `public`, para
  `temSenha: bool = passwordHash != null`, nem para contas e decisões sobre o que veio de `.all` (fora um campo com `visible if`).
- Em `.readable`, o que quem chama não pode ver conta como nulo no filtro, na soma e na ordem. Por isso negar um campo assim,
  como em `!p.author.suspended`, não compila (`FILTER_HIDDEN`): a mensagem mostra as saídas.
- Apagar o registro apontado por um `id(X)` leva junto os de `cascade` e solta os de `setNull`. O `forbid delete` dos que
  iriam junto e o `require` dos que ficariam sem a ligação valem também aí: quem apaga recebe o erro deles (403, em um `forbid` sem `else`).
  `setNull` não olha `forbid update`. Um `forbid delete` que só olha o registro de cima (`forbid delete: board.closed`, no cartão) não segura a cascata quando só
  uma pessoa muda e apaga o quadro (`allow write: ownerId == auth.id`): foi ela quem o fechou. Se quadro fechado não se apaga, diga em Board. Se mais alguém, um papel ou o
  servidor pode ter fechado, a cascata para; para ela passar, a rota apaga antes, com `Card.all.deleteMany({ boardId: board.id })`.
- `require` que olha outro registro (`require order.status == "open" else 409 OrderClosed`) vale em toda gravação deste, e não nas
  do outro: se ela conta filhos (`capacity >= Ticket.all.count({ eventId: id })`), escreva também em Ticket, com `event.capacity`.
