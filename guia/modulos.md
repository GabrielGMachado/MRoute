## Módulos: projeto grande, em várias pastas

Os arquivos direto em `src/` são um módulo só, `app`, e o que é de um vale no outro. Quando o projeto cresce, cada pasta em `src/` é um módulo, com quantos arquivos `.mroute`
quiser; a ordem das declarações não importa. O que é de outro módulo leva o nome dele, sem importar nada, e precisa de `export`: `users.User`, `id(orders.Order)`.

```mroute src/app.mroute
app exemplo {
  roles: [admin, member, auditor]
  identity: users.User
  database: postgres
  port: 5000                          // sem ela, 8080
  timezone: "America/Sao_Paulo"       // em que hora o dia começa; sem ela, UTC
  readOnly: [auditor]                 // papéis que recebem 403 em toda rota que grava
}
```

```mroute src/notices/notices.mroute
entity Notice {
  userId: id(users.User) cascade
  text: string(1..200)
  createdAt: time = now()
  allow read: userId == auth.id
}

export fn notify(userId: id(users.User), text: Notice.text) { Notice.all.create({ userId, text }) }

route GET /notices -> 200 [Notice] = Notice.list({}, { limit: 50, orderBy: createdAt.desc })
```

- Só o próprio módulo grava nas suas entidades. Para outro gravar, ele oferece uma função, e o outro chama `notices.notify(post.authorId, "...")`, na mesma transação.
- Dois módulos não podem usar um ao outro: o que é dos dois vai para um terceiro.
- `mroute context` mostra o mapa do projeto; `mroute context orders`, um módulo; `mroute context "POST /orders"`, uma rota e só o que ela usa; `mroute context orders.Order`, quem usa
  isso. `mroute explain orders` conta em português o que cada rota faz e quem ela deixa passar, e `mroute access`, quem vê e muda cada registro.
- `mroute check --json` devolve cada problema com `code`, posição e correção, e `mroute fix` aplica as que têm `safe: true`. Quando vem `options`, a decisão é sua: escolha pelo pedido.
- `mroute lock` guarda o contrato: daí em diante, mudar uma rota de um jeito que quebra quem usa a API vira erro.
- `mroute openapi` escreve o contrato em OpenAPI, e `mroute token admin ID` dá um token para experimentar.

### A partir de um contrato

`mroute import openapi.yaml` (ou `.json`) escreve as rotas e os tipos de um OpenAPI em `src/api/`, cada rota com o corpo `todo`: ela responde 501 até você escrever o que faz, e `mroute check` lista as
que faltam. Quem pode chamar vem do contrato, quando ele diz. As entidades são suas: crie as que as rotas pedem e troque cada `todo`.

```
route GET /pets?{ limit?: int(..100) } -> 200 [Pet] { todo }
route POST /pets NewPet -> 201 Pet { todo "falta gravar" }
```
