## Arquivos, zip, pastas e programas

```mroute src/posts.mroute
entity Post {
  title: string(1..120)
  photo: file(..5mb, "image/png" | "image/jpeg")       // ou "image/*"; sem a lista, qualquer tipo
  extras: [file(..10mb)](..3) = []
  allow read, create, update: public
}

// O cliente manda multipart/form-data, ou JSON com o arquivo em base64. Na resposta, um arquivo é { name, type, size, url }.
route POST /posts Post { title, photo, extras? } if public -> 201 Post = Post.create(input)

route GET /posts/{post: Post}/photo if public -> 200 file {
  cache: hours(1)                                     // o próprio arquivo, com o tipo dele; aceita pedaços (Range)
  return post.photo
}

// Aqui o corpo é o próprio arquivo.
route PUT /posts/{post: Post}/photo file(..5mb, "image/*") if public -> 200 Post = post.update({ photo: input })

route POST /read form { file: file(..2mb), upper: bool = false } if public -> 200 text {   // `form`: só formulário, sem JSON
  let text = input.file.text() else fail 400 NotText   // nulo se não for um texto
  return input.upper ? upper(text) : text
}

route POST /pack form { files: [file(..5mb)](1..20) } if public -> 200 file {
  return zip(input.files, "tudo.zip")                  // unzip(arquivo) devolve a lista, ou nulo se não é um zip
}
```

- Um arquivo tem `name` (limpo), `type` (visto pelo conteúdo: o que o cliente diz não vale), `size`, `hash` (sha256), `url`, `text()` e `base64()`. `url` baixa sem se
  identificar e vale por uma a duas horas: mande-a só a quem pode ver. O registro guarda o arquivo: trocado ou apagado o registro, o conteúdo sai em até 30
  horas, e um link já dado continua valendo até vencer.
- Tamanho ou tipo errado já é 400. `toFile("notas.csv", texto)` faz um arquivo; com `download("nome.pdf")`, o navegador guarda em vez de mostrar.
- O conteúdo fica no banco; com `FILES_URL=file:///pasta` ou `s3://balde/prefixo?region=...` no ambiente, lá. O que nenhum registro usa mais sai depois de um dia; cada banco só apaga o que ele mesmo guardou, e nada que outra versão do programa ainda aponte.
- Em um teste, `sampleFile("foto.png")`, ou `sampleFile("grande.png", 6_000_000)`; `let f = GET /posts/{p.id}/photo -> 200` é um arquivo, e `GET {p.photo.url} -> 200` segue um endereço.

Programas da máquina e pastas dela se declaram no `app`: `programs: [ffmpeg, pdftotext, "g++"]` e `folders: { songs: "/data/songs" }` (ou `"data/songs"`, dentro da
pasta em que o servidor roda; se não existe, é criada ao gravar).

```
let r = run("ffmpeg", ["-i", input.video, "-frames:v", "1", "frame.png"], { timeout: minutes(1) })
if (r.code != 0) fail 400 BadVideo                     // r.text é o que ele escreveu, e r.error, a saída de erros
return r.file("frame.png") else fail 404 FrameNotFound // o que ele deixou na pasta dele; r.files() são todos
let g = run("g++", ["-fsyntax-only", toFile("main.cpp", input.code)])

let song = folders.songs.file(input.name) else fail 404 SongNotFound   // `..` não sai da pasta; o tipo vem do conteúdo ou da extensão
let names = folders.songs.list("rock")                                 // ["rock/a.mp3", "rock/b.mp3"]: o nome a partir da pasta, em ordem
let all = folders.songs.list({ recursive: true })                      // também os das pastas de dentro
if (!folders.songs.exists("rock")) fail 404 AlbumNotFound              // arquivo ou pasta; list de uma que não existe é []
folders.songs.save("a.mp3", input.file)                                // e .append("log.txt", `${linha}\n`) e .delete("a.mp3")
```

Cada argumento de `run` é um item, e nenhum passa por um shell. Um arquivo vira o caminho dele, em uma pasta que some no fim; um que veio na chamada ganha um nome neutro, `file1` e a
extensão do que ele é. Um valor de fora que começa com `-` é 400, para não virar uma opção; `flag(x)` libera um que a rota já conferiu.
