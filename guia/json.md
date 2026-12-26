## JSON: objetos, uniões, mapas e JSON livre

Tudo isto serve no corpo, na resposta, em campos de entidade e dentro de outro tipo.

```mroute src/store.mroute
type Address = { street: string(1..80), city: string(1..40), geo?: { lat: float, lng: float } }
type Payment = { kind: "card", last4: string(4) } | { kind: "pix", key: string(1..77) }   // o campo com um texto fixo diz qual é
type Folder = { name: string, children: [Folder] }

entity Sale {
  address: Address
  payments: [Payment](..5) = []
  labels: { [string(1..20)]: string(..40) }(..10) = {}    // mapa: chaves que variam, todas com o mesmo tipo de valor
  meta: json(..4kb) = {}                                   // qualquer JSON; sem limite escrito, até 64 kb
  allow read, create, update: public
}

route POST /sales Sale { address, payments, meta? } if public -> 201 Sale = Sale.create(input)

route POST /sales/{sale: Sale}/pay Payment if public -> 200 Sale {
  if (input.kind == "card") {                              // aqui dentro existem os campos de card, e no `else`, os do outro
    if (input.last4 == "0000") fail 409 CardRefused
  } else if (len(input.key) < 3) fail 409 BadKey
  if (len(sale.payments) >= 5) fail 409 TooManyPayments
  return sale.update({ payments: [...sale.payments, input], labels: { ...sale.labels, last: input.kind } })
}

route GET /sales?{ city?: string, color?: string } if public -> 200 [Sale]
  = Sale.list(s => s.address.city == query.city && s.labels.color == query.color && s.meta.origin.channel != "test")

route POST /events json(..64kb) if public -> 200 { type: string?, amount: int, first: string, tags: [string] } {
  let first = input.items[0].name as string else fail 400 NoItem
  return {
    type: input.type as string,                            // `as` dá nulo se não estiver lá, ou se for de outro tipo
    amount: input.data.object.amount as int ?? 0,
    first,
    tags: input.tags as [string] ?? []
  }
}
```

- Ler de um `json` nunca falha: `x.a.b[0]["um nome"]` é `json?`, nulo se faltar qualquer pedaço. `x as int`, `as float`, `as bool`, `as time`, `as [string]`, `as Address`,
  `as { [string]: json }` dão o valor com tipo. Em um filtro, `e.data.type == "x"` compara direto.
- Escrever um `json`: qualquer valor serve, `{ origem: "site", itens: [1, "a", null], ...sale.meta, [chave]: 1 }`.
- Mapa: `m[k]` e `m.nome` são `valor?`; `m.has(k)`, `m.keys()`, `m.values()`, `m.entries()` (com `key` e `value`), `m.without(k)`, `len(m)`, `for k, v in m`, e, em
  uma `var`, `m[k] = v`. O tipo se escreve: `var total: { [string]: int } = {}`. De uma lista: `l.groupBy(x => x.city)` (mapa de listas), `l.countBy(x => x.city)`,
  `l.toMap(x => x.id, x => x.name)`.
- Corpo ou resposta que não é um objeto com campos: `route PUT /items [Item](1..100) -> 200 [string]`, `route PUT /totals { [string]: json } -> 200 int`.
