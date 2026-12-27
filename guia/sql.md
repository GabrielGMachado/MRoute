## SQL escrito à mão

Só para o que as buscas não dizem: várias etapas (`with`), janelas (`over`), as 2 últimas de cada uma, uma função que o banco já tem. Total, contagem e soma por
grupo são `Task.select(...)`: veja `mroute guide filtros`.

```mroute src/gastos.mroute
entity Wallet { ownerId: id(User) = auth.id, name: string(1..40), allow read, write: ownerId == auth.id }
entity Expense { walletId: id(Wallet) cascade, amount: money, day: date, allow read, create: wallet.canRead }

sql fn byDay(wallet: id(Wallet), since: date) -> [{ day: date, total: money, soFar: money }] """
  with d as (select day, sum(amount)::bigint as total from app_expense where wallet_id = :wallet and day >= :since group by day)
  select day, total, (sum(total) over (order by day))::bigint as so_far from d order by day
"""

route POST /wallets Wallet { name } -> 201 Wallet = Wallet.create(input)
route POST /expenses Expense { walletId, amount, day } -> 201 Expense = Expense.create(input)
route GET /wallets/{wallet: Wallet}/days?{ since: date } -> 200 [{ day: date, total: money, soFar: money }] = byDay(wallet.id, query.since)
```

- **Só lê.** O próprio banco recusa uma gravação, também a que uma função dele faria. Para gravar, `Expense.create(...)` e `expense.update(...)`: aí as regras valem.
- **As regras `allow` não valem dentro dela.** Por isso a chamada diz de quem são os dados, `byDay(wallet.id, ...)` ou `mine(auth.id)`, e o `where` usa isso. Sem dizer,
  a rota precisa ser de um papel, `if admin`; se é mesmo para todos, `sql fn board() -> [...] public """..."""`.
- `:name` é um parâmetro, e nunca vira pedaço do SQL. Textos, números, datas, ids, listas (`x = any(:ids)`), e nulos (`string?`). Se o banco não souber o tipo, `:id::uuid`.
- O tipo depois de `->` diz as colunas: o campo `soFar` é a coluna `so_far`. Uma lista, `[{ ... }]`; uma linha que pode faltar, `{ ... }?`; um valor, `int`. Um objeto dentro
  de outro é uma coluna `jsonb`. `sum` de inteiros dá `numeric`: feche com `::bigint`.
- A tabela de `Expense`, em um arquivo solto de `src/`, é `app_expense`; em `src/shop/`, `shop_expense`; `BlogPost` é `app_blog_post`. A coluna de `walletId` é `wallet_id`. Com `table "x"`
  e `column "y"`, os nomes que você deu. Não escreva `public.` na frente: os testes rodam em um espaço à parte.
- Precisa de `database: postgres`, e os testes que passam por ela, de `mroute test --postgres postgres://...`. Nos testes, e ao subir, o servidor confere cada uma com o banco: coluna que
  falta ou de outro tipo aparece ali, e não na primeira chamada.
- Em uma rota que só lê, escreva uma busca por linha, na ordem em que se pensa: as que não dependem uma da outra vão ao banco na mesma viagem, sozinhas, todas do mesmo instante. O que vem
  depois de um `if` que sai, ou de um 401, 403 ou 404, espera por ele. A mesma `sql fn`, com os mesmos valores, na mesma chamada, é perguntada uma vez só, a não ser que use `random()` ou o relógio.

**O que o banco recusa sozinho**, em um gatilho (`raise exception 'plan_limit'`) ou em uma `constraint`, vira uma resposta com `raises`, no bloco `app`; sem isso, é 500:

```mroute
raises: { plan_limit: 403 "Seu plano não permite mais carteiras", wallets_name_uq: 409 NameTaken }   // NameTaken é o nome que o cliente recebe
```
