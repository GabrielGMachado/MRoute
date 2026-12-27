## Tarefas: depois da resposta, com hora marcada, ou em outro serviço

Uma tarefa é o que o servidor faz sozinho. Ela tenta de novo se falhar, e não se perde se ele cair.

```mroute src/bookings.mroute
entity Court { name: string(1..60), price: money(1..) }

entity Booking {
  courtId: id(Court)
  userId: id(User) = auth.id
  startsAt: time
  price: money(1..)
  status: "pending" | "paid" | "refused" | "expired" | "check" = "pending"
  chargeId: string(1..80)?
  allow read, write: userId == auth.id
}

job charge(booking: Booking) {                            // um registro chega como está na hora em que a tarefa roda
  retry: 5                                                // tenta de novo até 5 vezes, depois de 10 s, 30 s, 90 s...; sem ela, até 9. Ou as esperas: [seconds(5), minutes(1)]

  let r = fetch(`${env.PAY_URL}/v1/charges`, { method: "POST", headers: { Authorization: `Bearer ${env.PAY_KEY}` },
    body: { amount: booking.price, reference: booking.id } }) else fail 502 PaymentsDown       // falhar é tentar de novo mais tarde
  if (r.status == 402) {                                  // uma resposta definitiva se grava, e a tarefa acaba
    booking.update({ status: "refused" })
    return
  }
  if (!r.ok) fail 502 PaymentsDown
  let chargeId = r.json.id as string(1..80) else fail 502 PaymentsDown
  booking.update({ status: "paid", chargeId })
  later remind(booking) at booking.startsAt - hours(24)
} else {                                                  // opcional: depois da última tentativa
  booking.update({ status: uncertain ? "check" : "pending" })   // uncertain: ninguém respondeu, e pode ter cobrado
}

job remind(booking: Booking) {
  if (booking.status != "paid") return                    // não há como cancelar uma tarefa: ela olha se ainda faz sentido
  sendEmail({ to: User.all.get(booking.userId).email, subject: "É amanhã", text: "Sua reserva é amanhã." })
}

job expire {
  every: minutes(5)                                       // ou "0 8 * * 1" (minuto, hora, dia, mês, dia da semana), no `timezone` do app
  Booking.all.updateMany(b => b.status == "pending" && b.startsAt < now(), { status: "expired" })
}

route POST /courts Court { name, price } if admin -> 201 Court = Court.create(input)

route POST /bookings Booking { courtId, startsAt: time } -> 201 Booking {
  let court = Court.get(input.courtId)
  let booking = Booking.create({ ...input, price: court.price })   // o preço é o que está guardado, e nunca o que quem chama manda
  wait charge(booking)                                    // confirma o que gravou, cobra e espera até 15 s
  return booking                                          // já com o resultado; ou ainda "pending", se demorou
}
```

Tudo ou nada na mesma chamada: a rota reserva, a tarefa chama o outro serviço, e o `else` dela devolve o que foi reservado.

```mroute src/tickets.mroute
entity Show { seats: int(0..), allow read: public, allow read, write: admin }

entity Ticket {
  showId: id(Show)
  userId: id(User) = auth.id
  status: "new" | "waiting" = "new"
  link: url?
  allow create: userId == auth.id
  allow read: userId == auth.id && status != "new"        // enquanto não deu certo, ninguém vê
}

job ask(ticket: Ticket) {
  retry: 0                                                // uma vez só: quem chamou está esperando
  let r = fetch(`${env.PAY_URL}/v1/links`, { method: "POST", body: { reference: ticket.id } }) else fail 502 PayDown
  if (!r.ok) fail 502 PayDown
  let link = parseUrl(r.json.link as string ?? "") else fail 502 PayDown
  ticket.update({ status: "waiting", link })
} else {
  let show = Show.all.get(ticket.showId)
  Show.all.update(show.id, { seats: show.seats + 1 })
  ticket.delete()
}

route POST /shows Show { seats } if admin -> 201 Show = Show.create(input)

route POST /shows/{show: Show}/tickets -> 201 Ticket {
  if (show.seats < 1) fail 409 SoldOut
  Show.all.update(show.id, { seats: show.seats - 1 })
  let ticket = Ticket.create({ showId: show.id })
  wait ask(ticket) else fail 502 PayDown                  // `else`: a tarefa desistiu, e já desfez
  return ticket                                           // como a tarefa o deixou
}
```

- `every: start` roda cada vez que o servidor liga, antes de ele atender: `if (!User.all.exists({ role: "admin" })) User.all.create({ ... })`.
- `later x(...)` põe na fila junto com o que a rota gravou: se ela falhar, a tarefa não existe. `later x(...) in minutes(5)`, `later x(...) at instante`.
- `wait x(...)` fica no corpo da rota, fora de `if` e de laço, e depois dele a rota só lê e responde. Ele espera 15 s: com `else`, deixe o `timeout` da chamada abaixo disso (o normal é 10 s).
- Os parâmetros são registros, ids, textos, números, objetos; um id que veio do cliente é conferido contra quem chama, como em um campo.
- Em uma tarefa não há `auth`, e as regras `allow` e `forbid` não valem: é o servidor. `require` e `unique` valem. Nas buscas, `.all`.
- Por isso, se ela muda ou apaga o registro que recebe, ou cria algo ligado a ele, a rota confere quem pede: `route DELETE /posts/{post: Post} if post.canDelete -> 202 { later purge(post) }`. Não é
  preciso para o que a rota acabou de criar, nem quando todos os que veem o registro podem mudá-lo. Se quem só vê pode pedir, como em um contador, a tarefa diz: `Post.all.update(post.id, { ... })`.
- Chamar outro serviço para cobrar, criar ou mandar algo (POST, PUT, PATCH, DELETE) só cabe em uma tarefa: a chamada vai com `Idempotency-Key`, a mesma
  em todas as tentativas, e a que deu certo não se repete. Para vários itens, uma tarefa por item: `for x in lista { later charge(x) }`.
- O que ela grava só aparece para os outros no fim, tudo junto, e um `fail` desfaz. Um estado que precisa aparecer antes, como "pending", quem grava é a rota; o que precisa ficar mesmo
  na tentativa que falhou, como a contagem delas, `save and fail 502 NotDelivered` guarda.
- Um laço que grava milhares de registros segura quem grava nas mesmas entidades. Com gente esperando, uma rota para em 5 s (15 s, se é a primeira da pessoa em 10
  minutos), sem gravar nada, e responde 503 `Busy`; uma tarefa, em 60 s. Limite a lista do corpo, `[...](1..500)`, ou grave um bloco por tarefa e peça o próximo com `later`.
- Para insistir sem fim, o `else` põe a tarefa na fila de novo: `later charge(booking) in hours(1)`.
- `build/bin/app -jobs` mostra as que esperam e as que desistiram, e `-retry ID` põe uma de volta.

```mroute
test "cobra uma vez" {
  let sent = fake POST "*/v1/charges" -> null             // o que o outro serviço responde; null, ninguém responde
  as admin
  let court = POST /courts { name: "Quadra 1", price: 5000 } -> 201
  as person("Ana")
  let b = POST /bookings { courtId: court.id, startsAt: now() + days(3) } -> 201
  expect b.status == "pending" && sent[0].body.amount == 5000
  let up = fake POST "*/v1/charges" -> 200 { id: "ch_1" } // o último `fake` vale mais
  wait seconds(15)                                        // em um teste, `wait` anda o relógio, e cada tarefa roda na hora dela
  expect len(up) == 1 && up[0].headers["idempotency-key"] == sent[0].headers["idempotency-key"]
  wait days(2)
  expect len(emails) == 1 && emails[0].subject == "É amanhã"
}
```
