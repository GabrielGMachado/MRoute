## Filtros: tudo o que cabe em uma busca

```
Task.readable.find(f)  .exists(f)  .count(f)               → Task?, bool, int
Task.readable.sum(points, f)  .avg(points)  .min(due)  .max(due)         sum dá 0 sem registros; os outros, nulo
Task.list(f, { limit: 50, offset: 0, orderBy: createdAt.desc })          → [Task]; sem limit, vêm todos, até 10 mil (ver X-Truncated)
Task.page(f, { ...query, orderBy: [a.asc, b.desc] })                     → { items, total }; devolvido direto, a lista toma o nome
                                                                           que a saída usa, como { tasks, total }
Task.select({ status, n: count(), pontos: sum(points), tarde: count(due < today()) }, f, { limit: 9, orderBy: n.desc })   → uma linha por status
Task.updateMany(f, { status: "done" })  .updateMany(f, t => { points: t.points + 1 })  .deleteMany(f)    → quantos
```

- `.all` antes de qualquer uma (`Task.all.list(f)`, `Task.all.update(id, { ... })`) passa por cima de `allow` e `forbid`. Entidade sem `allow` não usa nada disso.
- O filtro `t => condição` aceita `== != < <= > >= && || !`, contas, `search(t.title, x)`, `contains`, `startsWith`, `ids.includes(t.id)`, `t.tags.includes(x)`, `len(t.tags)`,
  ligações, campos calculados, `Outra.all.exists(o => o.taskId == t.id)` e contas como `t.copies > Outra.all.count({ taskId: t.id })`. Tudo roda no banco.
- Um filtro pode ter nome: `let where = t => t.total > 5`, e depois `Task.page(where, ...)`, `Task.readable.sum(total, where)` e `t => where(t) && t.open`.
- Parâmetro opcional de `query` que não veio tira do filtro a comparação em que aparece; se ela está em um `Outra.exists(...)`, sai o `exists` inteiro.
  Um sim ou não opcional: `n => query.unread != true || !n.read`; um que só vale para um papel: `let who = admin ? query.userId : auth.id`, e no
  filtro `l.userId == who`. Uma situação que não é um campo, com `state?: "open" | "over"`:
  `p => (query.state != "open" || !over(p)) && (query.state != "over" || over(p))`.
- Ordem: `a.asc`, `[a.asc, b.desc]`, `autor.name.asc`, `(gols - contra).desc` ou `query.sort == "new" ? createdAt.desc : title.asc`. Texto vai em ordem de dicionário, nulo por
  último, e empate segue a ordem de criação, na direção da última chave.
- "Meus pedidos" filtra pelo dono, mesmo que a regra já corte: `Order.list({ userId: auth.id })`.
- Para "carregar mais", com cursor: `mroute guide legado`.
