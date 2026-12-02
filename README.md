# «Կեռաս» կոմպիլյատոր

_2026-2027 ուսումնական տարում ԵՊՀ ՏՏԿՀԿ-ում կարդացվող «Կոմպիլյատորների հիմնահարցեր» դասընթացի համար։_

Կեռասը փոքր, BASIC-ից ածանցված լեզու է՝ նախատեսված կոմպիլյատորի
իրականացումը քայլ առ քայլ ցուցադրելու համար։ Այս պրոյեկտը պարունակում է
լեզվի scanner-ը, parser-ը, վերացական շարահյուսական ծառը, իմաստային
վերլուծիչը, LLVM IR-ի գեներատորի հիմքը և առանձին C runtime գրադարան։

## Ընթացիկ վիճակը

- Scanner-ը, parser-ը, AST-ը, անունների լուծումը և տիպերի ստուգումը
  աշխատում են և ունեն Catch2 թեստեր։
- `avium-runtime`-ը C17 static library է՝ տեքստերի, զանգվածների, I/O-ի,
  `NUM`/`STR`/`LEN`/`SQR`-ի և runtime սխալների համար։
- `IRCodeGen`-ը դեռ կմախք է. կան target layout-ը, `RuntimeAbi`-ն,
  ենթածրագրերի նախնական հայտարարումը, `main` wrapper-ը և `verifyModule`-ը,
  բայց statement-ների ու արտահայտությունների lowering-ը դեռ չկա։
- `examples/`-ի բոլոր `.bas` ֆայլերը համապատասխանում են քերականությանը.
  դրանց մի մասը միտումնավոր իմաստային սխալներով օրինակներ են։

Աշխատանքի մանրամասն հաջորդականությունը՝ [work-plan.md](work-plan.md),
կոդի գեներացիայի պլանը՝ [ir-codegen-plan.md](ir-codegen-plan.md),
runtime-ի պայմանագիրը՝ [runtime/design.md](runtime/design.md)։

## Պահանջներ

- CMake 4.2 կամ նորագույն
- C++23 և C17 կոմպիլյատորներ
- LLVM 23.x՝ development headers-ով
- Catch2 v3
- Ninja կամ Make

LLVM-ի և runtime-ի ABI-ն պետք է համապատասխանեն նույն թիրախին. LLVM-ի
`libz3`-ի հետ կապված հին հղումների դեպքում կարող է անհրաժեշտ լինել
վերակազմել `build/`-ը ընթացիկ LLVM-ի և z3-ի հետ։

## Կառուցում և թեստավորում

```sh
cmake -S . -B build
cmake --build build
ctest --test-dir build --output-on-failure
```

Մաքուր վիճակից կառուցելու համար.

```sh
cmake --build build --clean-first
```

Կոդի ձևաչափի ստուգում.

```sh
clang-format --dry-run --Werror src/*.cxx src/*.hxx tests/*.cxx tests/*.hxx \
    runtime/src/*.c runtime/src/*.h runtime/include/*.h
```

Runtime-ի text/array ownership-ը ստուգելու համար կարելի է առանձին
sanitizer build սարքել.

```sh
cmake -S . -B build-asan -DAVIUM_SANITIZE=address,undefined
cmake --build build-asan --target avium-runtime-tests
ctest --test-dir build-asan -R avium.runtime --output-on-failure
```

Հիմնական արտադրանքներն են՝

- `build/prunus` — կոմպիլյատորի driver-ը,
- `build/tests/prunus-tests` — Catch2 թեստերը,
- `build/runtime/libavium-runtime.a` — runtime static library-ն,
- `build/runtime/tests/avium-runtime-tests` — runtime-ի C ABI թեստը։

Այժմ `prunus`-ը կարդում է մեկ `.bas` ֆայլ և հաջող codegen-ի դեպքում
LLVM IR-ը տպում է stdout-ին։ Քանի որ codegen-ը դեռ ամբողջական չէ,
օրինակ՝ դատարկ `Main`-ը IR է արտածում, իսկ ավելի բարդ ծրագրերը դեռ
կարող են ավարտվել «unsupported AST node» սխալով։

## Պրոյեկտի կառուցվածքը

```text
src/            Կոմպիլյատորի C++23 կոդը
runtime/        C17 runtime static library-ն և C ABI-ն
tests/          Catch2 թեստեր և C ABI probe
specs/          Լեզվի և շարահյուսության ձևական նկարագրությունը
book/           Գրքի աղբյուրները
examples/       Կեռասի ամբողջական օրինակներ
experiments/    LLVM-ի հետ առանձին փորձարկումներ
```

## Փաստաթղթեր

- [Լեզվի նկարագրությունը](specs/00-language.md)
- [Շարահյուսությունը](specs/99-syntax.md)
- [Մոդուլային սպեցիֆիկացիաները](specs/README.md)
- [Գրքի բովանդակությունը](book/README.md)
- [Աշխատանքային պլանը](work-plan.md)
- [LLVM IR գեներացիայի պլանը](ir-codegen-plan.md)
- [Runtime-ի պահանջները](runtime/design.md)
