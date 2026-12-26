## Tipos: campos, listas e registros com contas

| Tipo | Observação |
| --- | --- |
| `string(1..80)`, `string(13)`, `string(3..40, /^[a-z]+$/)` | limite em caracteres, formato opcional; `string(1..80, /\S/)` não aceita só espaços |
| `int(0..100)`, `int(0..)`, `float`, `bool` | |
| `money` | inteiro em centavos, a partir de zero; `money(..)` se puder ser negativo. `price * quantity` já é `money` |
| `time`, `date` | instante, que entra e sai em UTC, `"2026-01-02T03:04:05Z"`; dia, `"2026-01-02"` |
| `month` | mês, `"2026-01"`: um texto que recusa o mês 13; em um filtro, `format(e.day, "yyyy-MM") == query.month`; o primeiro dia dele, `parseDate(query.month + "-01")` |
| `email`, `url`, `regex` | conferidos; e-mail vira minúsculo. Um texto montado no código passa por `parseEmail(x)`, `parseUrl(x)` e `parseRegex(x)`, nulos se não servirem |
| `id(User)` | ids de entidades diferentes não se misturam; `authorId: id(User)` dá também `author`, o registro |
| `"a" \| "b"`, `enum Cor { azul, verde }`, `Role` | valores fixos, escritos como texto; `Task.status.values` é a lista de todos |
| `[string(1..30)](0..5)`, `[int]`, `[Cor]` | lista, com limite de itens |
| `[Task]` | lista de registros, só fora de entidades |
| `{ a: int, b?: string }`, `[{ a: int }]`, `json`, `{ [string]: int }` | objetos, listas deles, JSON livre e mapas, também em entidades: `mroute guide json` |
| `file(..5mb, "image/png" \| "image/jpeg")` | arquivo: `mroute guide arquivos` |
| `Task.title` | o mesmo tipo do campo, também o `?` |
| `T?` | pode ser nulo. `code: string? = "x"`: o padrão vale se ninguém disse o campo; um `null` escrito na rota fica nulo |

- Nomes: `type Slug = string(3..40)`, `type Linha { a: int }`, `const prazo = days(7)`, `const teto = money(5000)`.
- Se quem cria escolhe o id: `id: string(..40)`. `randomCode()` são 22 letras impossíveis de adivinhar.
- `unique else 400 EmailInUse "a frase"` muda o status e o nome. `visible if condição else null` mostra o campo como nulo, em vez de sumir com ele.
- Em um período, `startsAt..=endsAt` conta também o fim, como em diárias. Fim antes do começo já responde 400 `EndBeforeStart`. Nulo nunca repete nulo. `index (orgId, name)` só acelera; `id(X)` e `unique` já têm o deles.

### Registros com contas

`type X of Entidade { ... }` só tem os campos escritos nele, e basta devolver o registro, ou uma lista deles, em uma rota cuja saída é o tipo:

```
type PostView of Post {
  id, title                                                   // copia campos; `...Post` copia todos, e `...PostCard`, os de outro tipo de Post
  autor: string = author.name
  dono: Person = author                                       // um registro ligado, em outro tipo
  cartao: PostCard = self                                     // o mesmo registro, em outro tipo
  curtidas: int = Like.all.count({ postId: id })
  minha: bool = authorId == auth.id
  podeMudar: bool = canUpdate
  comentarios: [CommentView] = Comment.list({ postId: id })
  tags: [string] = Tag.list({ postId: id }).map(t => t.name)
  meuVoto: id(Option)? = Vote.find({ postId: id, userId: auth.id })?.optionId
  resultado: Resultado? = closed ? { total: Vote.all.count({ postId: id }) } : null
  lucro: money = total - custo visible if admin
}
```

- O que vale em qualquer resposta fica melhor na entidade, com `=>`; no `type`, o que só uma rota mostra. Um pedaço de outro registro não precisa de um `type`: `dono: User { id, name } = author`,
  `comentarios: [Comment { id, text }] = Comment.list({ postId: id })`.
- Um registro ligado que quem chama não pode ver é `PRIVATE_DATA`, ou vem nulo se o tipo tiver `?`; um campo dele que pode aparecer mesmo assim, porque a regra
  daqui já basta, é `reveal(event.title)`.
- O que só vale em uma situação, mostre com a condição: `proposedBy: id(Team)? = status == "proposed" ? proposedById : null`.
- Tudo isso roda no banco, de uma vez para a lista inteira. Se a conta precisa de um laço, ela é feita ao responder: `mroute guide campeão`.
- Um `type` sem `of`, com outros campos: em `200 { ...PostView, extra: int }`, devolva `{ ...post, extra: 1 }`.
