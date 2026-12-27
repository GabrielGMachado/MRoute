# MRoute

Uma linguagem para APIs, feita para uma IA escrever e o compilador conferir. Você escreve arquivos `.mroute`; sai um servidor em Go, um programa só.

> **Beta.** Não guarde nela dados reais de outras pessoas. Vinte buscas por furos já acharam e fecharam mais de 75 problemas graves, a última ainda achou dois, e falta uma auditoria feita por pessoas.

```
entity Task {
  ownerId: id(User) = auth.id
  title: string(1..200)
  due: date?
  doneAt: time?
  status: "open" | "late" | "done" => doneAt != null ? "done" : due < today() ? "late" : "open"

  allow read, write: ownerId == auth.id
  forbid update: doneAt != null else 409 AlreadyDone
}

route POST /tasks Task { title, due? } -> 201 Task = Task.create(input)
route GET /tasks?{ status?: Task.status, ...page } -> 200 { tasks: [Task], total: int }
  = Task.page({ status: query.status }, { ...query, orderBy: due.asc })
route POST /tasks/{task: Task}/finish -> 200 Task = task.update({ doneAt: now() })
```

As rotas não conferem quem é o dono, não abrem transação e não tratam duas pessoas ao mesmo tempo. O compilador e o servidor cuidam disso.

## Instalar

Por enquanto, só Linux x86-64. Não pede o Go instalado, e depois de instalado não usa a internet.

```sh
pip install --pre mroute
mroute new api && cd api      # cadastro, login e perfil já prontos
mroute test                   # confere tudo, explica os erros e roda os testes
mroute run                    # http://localhost:8080, e uma página para experimentar em /docs
```

## Pôr no ar

`mroute build` gera um programa só, que fala com um Postgres. [guia/publicar.md](guia/publicar.md) traz o `Dockerfile` e o `fly.toml` prontos: o contêiner foi testado, a Fly ainda não.

## Para uma IA

Cole isto em um chat que tenha um terminal Linux, com o pedido da sua API embaixo:

```
Escreva esta API em MRoute, uma linguagem que você nunca viu. Rode `pip install --pre mroute`, depois `mroute new api`, entre na pasta e leia o AGENTS.md inteiro.
Escreva src/api.mroute e rode `mroute test` até passar. No fim, me mande a pasta do projeto, sem `build`, e diga quantos testes passaram.
```

## O que já foi medido

Dez IAs pequenas, que nunca tinham visto a linguagem, escreveram juntas um sistema de 514 rotas: 718 de 723 conferências escondidas certas na primeira entrega. Outras vinte, que nunca tinham visto o sistema, fizeram uma mudança cada uma em até cinco minutos: 20 de 20 certas, sem quebrar o que já havia. A linguagem, os pedidos e a prova são de quem a fez, e a prova teve três erros corrigidos depois de ver as respostas; sem isso, seriam 709 e 18.

Em outra prova, com quatro pedidos cheios de detalhes de protocolo, a 3.1 **perdeu**: 157 conferências certas de 256, contra 243 do FastAPI e 245 do TypeScript, escritos por IAs iguais. A 3.2 foi feita para fechar essa diferença, e ainda não foi medida de novo com pedidos novos.

## O que mudou na 3.2 beta

- Cada pedido diz o seu protocolo: nomes dos erros (`codes`), uma função antes de tudo (`before`), limite de corpo, sessão em um cabeçalho seu, cookies estritos.
- `sql fn`: uma consulta escrita à mão, que só lê e é conferida com o banco ao subir; `raises`: o que um gatilho do banco recusa vira resposta.
- Um Postgres que já existe, também do Supabase, com a pessoa e as tabelas ligadas à chave dela.
- Reserva mais pagamento, tudo ou nada: `wait cobra(x) else fail 502 fora`.

**Beta 2 (27/12):** conserta um erro que passava calado: `lista.last()` e `lista[-1]` davam sempre nulo, e agora dão o último item. Se você usa a 3.1 ou a 3.2 beta 1, atualize. Também compila uma `fn` que pode falhar com um `while` antes do `return`, que antes parava na hora de gerar o servidor.

## O que tem aqui

| | |
| --- | --- |
| [MANUAL.md](MANUAL.md) | o guia, o mesmo que `mroute new` põe no projeto como `AGENTS.md` |
| [guia/](guia) | um arquivo por assunto: HTTP, tarefas, arquivos, tempo real, regras, testes, pôr no ar |
| [exemplos/](exemplos) | projetos que compilam e passam nos testes |
| [dist/](dist) | o pacote publicado no PyPI, com a soma de conferência |

## Licença

De graça para usar, também para ganhar dinheiro: as APIs que você cria são suas. O compilador é fechado, e não dá para copiá-lo nem revendê-lo. O texto completo está em [LICENSE](LICENSE).

O pacote traz partes do Go, para não pedir que você o instale: a licença delas está em `go/LICENSE`, dentro dele.
