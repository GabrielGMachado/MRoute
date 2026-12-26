## Receitas

```
// Login: `.all` acha qualquer pessoa, e `reveal` diz que a senha já provou quem é.
let user = User.all.find({ email: input.email }) else fail 401 InvalidCredentials
if (!checkPassword(input.password, user.passwordHash)) fail 401 InvalidCredentials
return { token: issueToken(user.id, user.role), user: reveal(user) }

// Contar uma tentativa errada, mesmo falhando.
Link.all.update(link.id, { tries: link.tries + 1 })
save and fail 401 WrongPassword

// Curtir uma vez só: ache ou crie, sem medo de corrida.
Like.upsert({ postId: post.id, userId: auth.id })

// Uma fila, em que só as rotas mexem: sem `allow`, ninguém a vê. A posição é quantos chegaram antes, e o próprio.
entity Waiting { bookId: id(Book) cascade, userId: id(User), seq: int = autoincrement(), unique (bookId, userId) else AlreadyWaiting }
let mine = Waiting.all.find({ bookId: book.id, userId: auth.id }) else fail 404 NotWaiting
let position = Waiting.all.count(w => w.bookId == book.id && w.seq <= mine.seq)

// Baixa de estoque: a entidade tem `require stock >= 0 else 409 OutOfStock`.
product.update({ stock: product.stock - input.quantity })

// Dizer 409, e não 404, sobre algo que quem chama não pode ver: leia com .all só para decidir, grave seguindo a regra.
let expense = Expense.all.get(id)
if (expense.status != "approved") fail 409 NotApproved
return Expense.update(id, { status: "paid" })

// O campeão, que precisa de um laço: CupBase tem tudo o que o banco calcula, CupView soma este, e nada é guardado. Toda rota devolve
// CupView, com `return view(cup)`, e uma lista, com `page.items.map(c => view(c))`. O `...cup` já traz os campos calculados de CupBase.
type CupView { ...CupBase, champion: TeamRef? }
fn view(cup: Cup) -> CupView {
  return { ...cup, champion: cup.finished ? standings(cup.id)[0]?.team : null }
}

// Encerrar (apagar) a conta sem perder o histórico. Em User: `closedAt: time? hidden`, `forbid read: closedAt != null` (some para todos; os
// campos `public`, como o nome, continuam onde já apareciam) e `forbid auth: closedAt != null else 401 AccountClosed`. O e-mail fica livre.
User.update(auth.id, { closedAt: now(), name: "Conta encerrada", email: `${randomCode()}@conta.invalid`, passwordHash: hashPassword(randomCode()) })

// Quem pode apagar sem poder ver (admin e o rascunho alheio) recebe 404 em `{post: Post.slug}`. Receba `{slug: string}`:
let post = Post.all.find({ slug }) else fail 404 PostNotFound
if (!post.canDelete) { if (post.canRead) fail 403 Forbidden else fail 404 PostNotFound }
Post.delete(post.id)

// Entrar com um código em algo que ainda não posso ver: o código decide, e por isso `.all`. Grave com `team.id`, o do registro
// lido: um id que veio na chamada seria conferido, e daria 404. Comparar com um código `visible if` pede `reveal`:
// `let cup = Cup.all.get(cupId)` e `if (reveal(input.code != cup.code)) fail 403 WrongCode`.
let team = Team.all.find({ code: input.code }) else fail 404 InviteNotFound
return Member.all.create({ teamId: team.id, userId: auth.id })

// Rascunho só para o autor, publicado para todos.
allow read: status == "published" || authorId == auth.id

// Link público por código. Link tem `allow read: public`, e o documento não: por isso `.all` e `reveal`.
route GET /shared/{link: Link.code} {
  access: public
  output: 200 { title: string }
  writes: true

  Link.all.update(link.id, { views: link.views + 1 })   // quem abre não pode mudar o link; a rota pode
  return { title: reveal(Document.all.get(link.documentId).title) }
}
```
