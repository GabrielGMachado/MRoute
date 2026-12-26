## Tempo real: chat, avisos, painel

Uma rota que não acaba manda cada registro quando ele é criado, muda ou some. Quem grava não muda nada: o banco avisa, também de um servidor para outro.

```mroute src/chat.mroute
type MessageView of Message { id, text, author: string = author.name }

route GET /rooms/{room: Room}/live if room.canRead -> 200 stream MessageView
  = Message.live({ roomId: room.id }, { limit: 50 })
```

- `limit: 50` manda antes os 50 mais novos do que já existe, do mais antigo para o mais novo; sem ele, só o que mudar daqui em diante. `on: ["create"]` escolhe as
  mudanças, entre `"create"`, `"update"` e `"delete"`.
- O filtro é como o de `list`. A rota inteira se repete a cada mudança, só para o registro que mudou: o `access`, a regra `allow read` e os campos calculados
  valem de novo, e quem saiu da sala deixa de receber.
- Os clientes mandam pelas rotas comuns, como `POST /rooms/{room: Room}/messages`.
- O mesmo endereço serve SSE e WebSocket. SSE: `new EventSource(url)`; cada registro chega em `onmessage`, o que some, no evento `deleted`, `{"id": "..."}`, e
  `reset` diz que a lista vem de novo; quem cai volta de onde parou. WebSocket: os registros, `{"deleted": "id"}` e `{"reset": true}`. A resposta
  dura até uma hora, e acaba antes se o token vence ou se a chave de API é apagada: por WebSocket, abra de novo quando ela fechar.
- O navegador não manda `Authorization` nesses dois: o token vai em `?access_token=...`, ou no cookie de `session: cookie`.

```
test "a sala ao vivo" {
  as ana
  let feed = GET /rooms/{room.id}/live -> 200            // a lista que o cliente tem na tela, sempre em dia
  POST /rooms/{room.id}/messages { text: "oi" } -> 201
  expect len(feed) == 1 && feed[0].text == "oi"
}
```
