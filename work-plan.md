# Կեռասի նախագծի և գրքի աշխատանքային պլան

_Կազմված է 2026-11-26-ին՝ `src/`, `tests/`, `runtime/`, `specs/`, `book/` և `examples/` ամբողջական վերանայումից հետո։_

_Թարմացված է 2026-12-04-ին՝ կոդի և թեստերի դեմ ստուգումից հետո. `cmake --build build`-ը և `ctest`-ը (9/9) անցնում են, `clang-format --dry-run --Werror`-ը՝ առանց խախտման։ Գրքի և specs-ի կետերը այս անգամ չեն ստուգվել։_

## 1. Ընթացիկ վիճակը

### Արդեն աշխատում է

- Scanner-ը, parser-ը և AST-ը ծածկում են լեզվի ամբողջ շարահյուսությունը։
- `examples/`-ի բոլոր 21 ֆայլերը հաջողությամբ parse են լինում. դրանց մի մասը միտումնավոր իմաստային սխալներով օրինակներ են։
- Սիմվոլների աղյուսակը, անունների լուծումը և տիպերի ստուգումը աշխատում են. `semantic_test.cxx`-ը ծածկում է հիմնական դեպքերը։
- `avium-runtime`-ը C17 static library է. տեքստերի, զանգվածների, I/O-ի, `NUM`/`STR`/`LEN`-ի և runtime սխալների հիմքը կա։
- Runtime ABI-ի C/LLVM layout-ի թեստը անցնում է (`ctest -R avium.runtime.abi`)։
- `IRCodeGen`-ը սկզբնական հիմքի վրա ունի scalar lowering. աշխատում են target triple/DataLayout-ը, `RuntimeAbi`-ն, ենթածրագրերի նախնական հայտարարումը, C `main` wrapper-ը, `verifyModule`-ը, scalar `DIM`/`LET`/`RETURN`-ը, scalar արտահայտությունները (թվաբանություն, համեմատություններ, `AND`/`OR` short-circuit), `IF`/`ELSEIF`/`ELSE`-ը, `WHILE`-ը, `FOR`-ը, scalar `CALL`-ը և scalar user `Apply`-ը։ Text-ը, զանգվածները և builtin-ների lowering-ը դեռ unsupported են։
- Գրքի 1–6 գլուխները բովանդակալից են. 4–6 գլուխները հիմնականում համապատասխանում են ընթացիկ կոդին։

### Կարմիր վիճակ և հստակ թերություններ

1. ✅ **(լուծված)** Թեստային build-ը կոտրված էր `tests/symbols_test.cxx`-ի պատճառով. այժմ օգտագործում է `VariableSymbol`-ով API-ն, build-ը անցնում է։
2. ✅ **(լուծված)** Դատարկ `Main`-ի crash-ը. terminator-ի ստուգումը `ircodegen.cxx:716`-ում անվտանգ է (`block->empty() || ...`)։
3. ⚠️ **(մասամբ լուծված)** Կոդի գեներացիան այժմ ունի scalar lowering. իրականացված են `Dim`, `Let`, `Return`, `If`, `While`, `For`, `Number`, `Boolean`, `Variable`, `Unary`, `Binary` (ներառյալ `\`, `MOD`, `^`, համեմատություններ և `AND`/`OR` short-circuit-ով), scalar `Call`-ը և scalar user `Apply`-ը։ Դեռ «unsupported» են `Text`-ը, զանգվածները և builtin-ների lowering-ը։
4. ✅ **(լուծված)** `clang-format`-ի խախտումները չկան, ստուգումը անցնում է։
5. **Փաստաթղթերը հետ են մնացել կոդից.**
   - `book/ch07-llvm-ir.md`-ը ավարտվում է «հաջորդիվ կսկսեմ պլանավորել ու իրականացնել» արտահայտությամբ. բուն `IRCodeGen`-ը չի նկարագրվում։
   - `book/ch08-running.md`-ը և `book/ch09-projects.md`-ը դատարկ են (միայն վերնագիր)։
   - `book/ch06-semantic.md`-ում builtin-ների ցանկը հին է (4 հատ, `Print`-ը՝ ցանկացած պարզ տիպի), իսկ կոդում կա 6 builtin և `Print(TEXT)`։
   - `book/ch05-parsing.md`-ում գրված է 19 օրինակ, իրականում՝ 21։
   - `book/ch03-compiler.md`-ում դեռ հիշվում է `Visitor`, որը հեռացվել է, և runtime-ը՝ որպես «առանձին ճյուղ»։
   - `book/publish/cerasus.xml`-ը հին/ապագա լեզվի բառեր ունի (`EACH`, `IN`, `DO`, `LOOP`, `OPEN`, `READ`, `WRITE`, `LIBRARY`, `IMPORT`), `*.bal` ընդլայնում և underscore թույլատրող identifier regex։
   - `book/publish/ebook-metadata.yaml`-ում վերնագիրը «Ինտերպրետատոր» է, ոչ «Կոմպիլյատոր»։
   - `README.md`-ը գրեթե դատարկ է, իսկ `AGENTS.md`-ը նկարագրում է միայն վաղ frontend-ը և չի հիշում runtime-ը, LLVM-ը, IR-ը։
6. **Լեզվի սահմանման և իրականացման միջև կան անհամապատասխանություններ.**
   - `Print`-ը `specs/00-language.md`-ում և runtime-ի design-ում ընդունում է միայն `TEXT`, բայց գրքի բազմաթիվ օրինակներ `CALL Print x` են գրում `REAL` արգումենտով։
   - Զանգվածի չափի մասին `specs/00-language.md`-ը և `book/ch02-language.md`-ը ասում են «դրական թիվ, որի ամբողջ մասով որոշվում է քանակը»։ Որոշվել է պահել truncation-ը, ուստի runtime-ը պետք է ընդունի `2.5`-ը որպես 2 տարր։
7. **Լոկալ build-ի թակարդ.** LLVM-ի հետ կապված `prunus`-ը կարող է հին `libz3`-ի հղում պահել. անհրաժեշտ է վերակազմել/վերալինկել ընթացիկ LLVM-ի և z3-ի հետ։ Սա ծրագրի սխալ չէ, բայց պետք է գրել build-ի հրահանգներում։

## 2. Նախ պետք է կայացնել այս որոշումները

Առանց դրանց codegen-ը և գիրքը կշարունակեն իրարից շեղվել։

| Հարց | Առաջարկ | Ինչ է պահանջում |
|---|---|---|
| `Print`-ի տիպը | **Պահել `Print(TEXT)`-ը** և գրքի բոլոր `CALL Print <REAL>` օրինակները դարձնել `CALL Print STR(...)` | Փոխել `book/ch02`, `ch04`, `ch05`, `ch06` օրինակները. runtime-ի `avium_print_real`/`avium_print_bool`-ը մնում են չօգտագործված կամ հանվում են |
| Զանգվածի չափը | **Պահել truncation-ը** (`count = trunc(n)`, `count >= 1`), քանի որ այդպես է սահմանված լեզվում | Ուղղել runtime-ը և թեստերը. `specs/00-language.md`-ը պահում է «ամբողջ մասով» ձևակերպումը |
| `BOOL`-ի պահումը զանգվածում | C ABI-ի սահմանին օգտագործել `i8` load/store, `i1`-ի փոխարկումով | Codegen-ում `bool` զանգվածի element-ը կարդալ/գրել `i8`-ով, ոչ `i1`-ով |
| Տեքստի self-assignment | Ավելացնել `avium_text_copy_assign` runtime ֆունկցիա, որը նախ ոչնչացնում է հին արժեքը և դիմանում է `target == source`-ին | `runtime/include/texts.h`, `runtime/src/texts.c`, `RuntimeAbi`, ABI թեստ, codegen |
| Գնահատման կարգը | Սահմանել ձախից աջ (արգումենտներ, օպերանդներ, ինդեքս, արժեք) | Ավելացնել `specs/00-language.md`-ում. codegen-ը պահում է նույն կարգը |
| LLVM-ի տարբերակը | Պահել LLVM 23.x-ը և գրել նվազագույն պահանջը `README`/`AGENTS`-ում | CMake-ում ավելացնել `find_package(LLVM 23 CONFIG REQUIRED)` կամ փաստաթղթավորել |
| Օրինակների կարգավիճակը | Բաժանել `examples/valid/` և `examples/invalid/` կամ ավելացնել `.expect` ֆայլեր | Թեստերը չպետք է հենվեն հաստատուն 21 թվի վրա |

## 3. Milestone-ներ և կոնկրետ աշխատանք

### M0. Կանաչ baseline (առաջինը)

Նպատակը՝ մեկ հրամանով build + full `ctest` + format, առանց նոր ֆունկցիոնալություն ավելացնելու։

- [x] `tests/symbols_test.cxx`-ը տեղափոխել նոր API-ի. `symbols.declareVariable(VariableSymbol{"value", realType})`։
- [x] `IRCodeGen::emit(Subroutine&)`-ում terminator-ի ստուգումը դարձնել անվտանգ.
      `block->empty() || !block->back().isTerminator()`։
- [ ] Ավելացնել regression թեստ դատարկ `Main`-ի և դատարկ ենթածրագրի համար (Debug և Release)։
      _Առկա `ircodegen_test.cxx`-ի դատարկ `Main`-ի թեստն անցնում է (Debug build)։ Դատարկ ենթածրագրի առանձին թեստ և Release build-ի ստուգում դեռ չկան։_
- [x] `clang-format -i src/nameanalysis.cxx` և ստուգել ամբողջ `src/`, `tests/`, `runtime/`-ը։
- [x] `parser_test.cxx`-ում հեռացնել `count == 21` կոշտ ստուգումը. հաշվել դինամիկ կամ ստուգել expected ցանկով։
- [x] Վերակազմել `build/`-ը մաքուր վիճակից և գործարկել `ctest --output-on-failure`։
- [x] `README.md`-ում գրել LLVM/Catch2/CMake պահանջները և build/test հրամանները. նշել z3-ի վերալինկման դեպքը։
- [x] `AGENTS.md`-ը թարմացնել. ավելացնել `runtime/`, `ircodegen.*`, `runtimeabi.*`, `semantic`/`symbols`/IR թեստերը և LLVM կախվածությունը։

**Ընդունման չափանիշ.** `cmake -S . -B build && cmake --build build && ctest --test-dir build --output-on-failure`-ը անցնում է առանց crash-ի, և `clang-format --dry-run --Werror`-ը՝ առանց խախտման։

### M1. Runtime ABI-ի ամրապնդում

Նպատակը՝ codegen-ին տալ վստահելի, թեստավորված runtime պայմանագիր։

- [x] Ավելացնել `avium_text_copy_assign(avium_text* target, const avium_text* source, unsigned line)`.
      Վարքը՝ եթե `target == source`՝ no-op, հակառակ դեպքում destroy target, ապա copy։
- [x] `RuntimeAbi`-ում ավելացնել նոր declaration-ը և ABI թեստը։
- [x] Runtime թեստեր ավելացնել առանձին ֆայլերով.
      `arrays_test.c` (ստեղծում, zero-init, TEXT element-ի overwrite, destroy, սահմանների սխալ),
      `texts_test.c` (create/copy/copy_assign/destroy/move/concat/compare),
      `io_test.c` (`Print`, `Input`-ի CRLF/EOF, `NUM`, `STR`),
      `errors_test.c` (առանձին process-ով՝ non-zero exit և stderr)։
- [x] Ստուգել և ամրագրել՝ truncation-ից հետո զրոյական/բացասական չափը, index-ի ամբողջությունը, overflow-ը, `TEXT`-ի դատարկ արժեքը, self-assignment-ը, `avium_text_create`-ի `NULL data`-ն։
- [x] Որոշել `avium_print_real`/`avium_print_bool`-ի ճակատագիրը՝ օգտագործել ապագա overload-ի համար, թե հանել public ABI-ից։
      _Ժամանակավորապես պահվում են որպես ապագա `Print` overload-ի հնարավորություն. ընթացիկ codegen-ը դրանք չի կանչում։_
- [ ] Runtime-ը գործարկել ASan/LSan-ով (CMake option, օրինակ `AVIUM_SANITIZE=address,undefined`)։
      _CMake option-ը կա (`AVIUM_SANITIZE`), բայց sanitizer-ով build-ը այս վերանայման ժամանակ չի գործարկվել։_

### M2. Codegen-ի հիմքը և scalar արտահայտությունները

Սա `ir-codegen-plan.md`-ի Փուլ 2–3-ն է, բայց ավելի կոնկրետ՝

_Կարգավիճակ (2026-12-04). Փուլը հիմնականում ավարտված է. `codegen_scalar_test.cxx`-ը (16 թեստ) և `prunus.lli.scalar` smoke թեստը անցնում են։ Շեղում. ներկա կոդում `FunctionFrame`-ի փոխարեն օգտագործվում է `_frame` անունով, իսկ `Storage`-ը՝ `IRCodeGen::Storage` struct-ով։_

- [x] `IRCodeGen`-ում ավելացնել `FunctionFrame`/`Storage`.
      `SymbolId -> Storage{...}` քարտեզ և `_frame` (`ircodegen.hxx`)։
- [x] `Subroutine`-ի համար ստեղծել `entry` և `body` block-եր, `cleanup` block, return slot։
      Բոլոր `alloca`-ները՝ entry block-ում. parameter-ների պատճենումը՝ entry-ում (`storeParameters`)։
- [x] Սահմանել `RValue`/`Value` ներկայացում՝ scalar, text (storage pointer + owned), array (descriptor pointer)։
      `RValue` ունի `scalar`, `text`, `array` ֆաբրիկներ։ Text/array-ի lowering-ը դեռ չկա (M4, M5)։
- [x] Լրացնել default արժեքները՝ `REAL 0.0`, `BOOL false`, `TEXT` դատարկ borrowed, array `null`։
      `defaultValue`/`storeDefault`։ Հիմնականում scalar-ի համար, TEXT/array-ը դեռ չեն ծածկված։
- [x] Իրականացնել `Number`, `Boolean`, `Variable`, `Unary`, `Binary` (առանց `Index`/`Conc`), `Let` scalar-ների համար։
- [x] `AND`/`OR`-ը՝ կարճ հաշվարկման branch + PHI, ոչ `select`։ (`emitLogical`)
- [x] `\`-ը՝ `fdiv` + `llvm.trunc`; `MOD`-ը՝ `frem`; `^`-ը՝ `llvm.pow.f64`։
- [x] `RETURN`-ը՝ return slot + cleanup block. _Բոլոր ճյուղերը cleanup-ով են անցնում M3-ի control-flow մասում։_
- [x] Թեստեր՝ scalar LET, բոլոր թվաբանական/համեմատական/տրամաբանական գործողությունները, short-circuit, early return, `verifyModule`։

**Ընդունման չափանիշ.** `SUB Main`-ից բացի, scalar-only ծրագրերը գեներացնում են վավեր IR, և `lli`-ն կատարում է դրանք առանց runtime կանչերի։ _Ձեռք է բերված `scalar_smoke.bas`-ի `lli` թեստով (`prunus.lli.scalar`)։ `case01`-ը դեռ չի ստուգվել որպես ամբողջություն։_

### M3. Control flow և user subroutine-ներ

Սա Փուլ 4–5-ն է։ _Control-flow մասը (Փուլ 1), scalar `CALL`/`Apply`-ը,
արգումենտների կարգը, բազմաարգումենտ կանչերը, forward/recursive/mutual
execution-ը և բացասական/անվտանգ սխալի դեպքերը ավարտված են։ Մանրամասն պլանը՝
[`ir-codegen-plan.md`](ir-codegen-plan.md)-ի «Փուլ 5․ user subroutine-ների
կանչեր» բաժնում։ Այս փուլում սահմանափակվում ենք scalar պարամետրերով և
վերադարձվող արժեքներով։_

- [x] `IF`/`ELSEIF`/`ELSE`՝ condition/then/next/merge block-երով. terminator-ից հետո այլևս հրաման չավելացնել։
- [x] `WHILE`՝ condition/body/exit block-երով։
- [x] `FOR`՝ begin/end/step-ը մեկ անգամ հաշվարկել, counter-ը՝ slot-ում, դրական/բացասական քայլի `<=`/`>=`։
- [x] `CALL`՝ procedure կանչ, առանց արդյունքի։
- [x] `Apply`՝ user function կանչ, `REAL`/`BOOL` անմիջական արդյունքով։
- [x] Արգումենտների ձախից աջ հաշվարկ և բազմաթիվ scalar արգումենտներ։
- [x] Scalar պարամետրերի փոխանցում արժեքով և scalar return value։
- [x] Forward, recursive և mutual calls՝ արդեն իսկ նախնական հայտարարումների հիմքի վրա։
- [x] Կանչերի սխալների և բացակայող binding-ների անվտանգ մշակում՝ `Error`-ով, առանց crash-ի։
- [x] `definitelyReturns`-ի հետ համաձայնեցնել codegen-ի cleanup-ը. անհասանելի հրամանները բաց թողնել։
- [x] Թեստեր՝ nested `IF`/`WHILE`/`FOR`, դատարկ մարմիններ, early return։
- [x] Թեստեր՝ `Gcd`/`Fact`/`IsEven`–`IsOdd` տրամաբանությունը, recursion-ը և mutual recursion-ը։

**Ընդունման չափանիշ.** Մի քանի user subroutine-ով, առանց text/array-ի ծրագիր գեներացնում և կատարում է ճիշտ արդյունք (կարելի է ստուգել IR-ի կամ test-only C wrapper-ի միջոցով)։

### M4. Տեքստ, runtime builtin-ներ և ownership

Սա Փուլ 6-ն է և ամենազգույշ մասը։ _Մանրամասն պլանը՝
[`ir-codegen-plan.md`](ir-codegen-plan.md)-ի «Փուլ 6 (ընթացիկ բաժանմամբ՝
Փուլ 3)․ `TEXT`, ownership և builtin-ներ» բաժնում։_

- [ ] Տեքստային լիտերալի համար ստեղծել private global `[N x i8]` և `%avium.text` constant handle (`owned = false`)։
- [ ] Դատարկ տեքստի համար մեկ ընդհանուր global handle։
- [ ] `TEXT` լոկալի համար `alloca %avium.text`; parameter-ի համար entry-ում `avium_text_copy`; result-ի համար՝ caller-ի pointer։
- [ ] `TEXT` արտահայտության համար կրել `owned` դրոշը. owned temporary-ները ոչնչացնել օգտագործումից անմիջապես հետո, cleanup-ը՝ որպես վերջին ցանց։
- [ ] `LET`/`RETURN`/զանգվածի տարրի վերագրման համար՝ move-assign owned-ի, copy-assign borrowed-ի դեպքում։
- [ ] `&`-ը՝ `avium_text_concat`; `=`, `<>`, `<`, `<=`, `>`, `>=`՝ `avium_text_compare` և `icmp`։
- [ ] `Print`, `Input`, `NUM`, `STR`, `LEN` builtin-ները՝ ըստ `SubroutineSymbol::builtin`-ի և canonical անվան. `LEN`-ի text/array տարբերակը՝ ըստ արգումենտի տիպի։
- [ ] `TEXT`-ի `LET`-ը, argument-ը, return-ը և temporary-ն ծածկել self-assignment/overwrite/loop-ի թեստերով։
- [ ] End-to-end՝ `Hello, world!`, `STR`/`NUM`/`Input`, text concatenation, `case13`։

**Ընդունման չափանիշ.** Առաջին անգամ `prunus`-ով ստացված IR-ը կարելի է object-ի վերածել, կապակցել `avium-runtime`-ի հետ և գործարկել՝ ստանալով ճիշտ stdout/stderr/exit code։ Այս պահին արժե ավարտել `book/ch07`-ի text-ownership բաժինը։

### M5. Զանգվածներ

Սա Փուլ 7-ն է։

- [ ] Local array slot-ը՝ `ptr`, entry-ում `null`; `DIM`-ի պահին destroy old + `avium_array_create`։
- [ ] `DIM`-ի size-ը՝ մեկ անգամ. չափի/ինդեքսի ստուգումը՝ runtime-ին։
- [ ] `a[i]`՝ `avium_text_array_at`/`avium_real_array_at`/`avium_bool_array_at`; `BOOL`-ը՝ `i8` load/store։
- [ ] `TEXT` array element-ի assignment-ը՝ copy-assign/move-assign; reader-ը՝ borrowed pointer։
- [ ] `LEN(array)`, array parameter-ի mutation, borrowed descriptor-ը cleanup-ում չոչնչացնել։
- [ ] Կրկնվող `DIM`-ը loop-ում, բոլոր element type-երը, սահմանային index-ները, runtime սխալները։
- [ ] End-to-end՝ `case19` (array parameter + `LEN` + `FOR`), `case20` (array + function + `Print`), text array overwrite։

**Ընդունման չափանիշ.** Array-ներով բոլոր վավեր օրինակները աշխատում են native executable-ով, իսկ սահմանային դեպքերը՝ կանխատեսելի runtime սխալով։

### M6. CLI, object/executable և օրինակների փաթեթ

Սա Փուլ 8-ն է։

- [ ] CLI՝
      `prunus --emit-ast source.bas`
      `prunus --emit-llvm [-o out.ll] source.bas`
      `prunus --emit-obj [-o out.o] source.bas`
      `prunus --link [-o program] source.bas`
      `prunus --help`, `--version`։
- [ ] `--emit-ast`-ը միացնել `AstLisp`-ին (այն արդեն կա և թեստավորված է)։
- [ ] Object emission՝ `llvm::TargetMachine::addPassesToEmitFile` + `InitializeNativeTargetAsmPrinter`։
- [ ] Executable link՝ object + `avium-runtime` static library + `-lm`; օգտագործել `clang`/`cc` driver-ը կամ LLVM linker-ը. runtime library-ի ուղին՝ CMake-ից փոխանցված։
- [ ] `examples/`-ը բաժանել `valid/` և `invalid/`, ավելացնել expected output/exit/diagnostic ֆայլեր։
- [ ] End-to-end CTest՝ յուրաքանչյուր valid օրինակի համար՝ compile → link → run → stdout/stderr/exit համեմատություն։
- [ ] ASan/LSan-ով գործարկել text/array ownership-ի բոլոր ուղիները։
- [ ] Թարմացնել `README`-ը՝ CLI-ի օրինակներով։

### M7. Գրքի ավարտը

Գիրքը պետք է գրվի **զուգահեռ** codegen-ի հետ, ոչ վերջում։ Ամեն milestone-ից հետո ավելացնել համապատասխան բաժինը։

#### ch02 — Լեզվի նկարագրություն

- [ ] Ուղղել `Scalar` օրինակի `u/v` ↔ `a/b` անհամապատասխանությունը։
- [ ] `CALL Print x/y/values[index]/total` օրինակները դարձնել `STR(...)` (եթե ընտրվի strict `Print(TEXT)`)։
- [ ] Ուղղել `TypeName = 'REAl'` տպագրական սխալը, `??`-ը և `{TODO ...}`-ն։
- [ ] Ավելացնել builtin-ների ամբողջական աղյուսակը (`Print`, `Input`, `NUM`, `STR`, `LEN`)։
- [ ] Հստակեցնել զանգվածի չափի կանոնը և գնահատման կարգը։

#### ch03 — Կոմպիլյատորի կառուցվածքը

- [ ] Հեռացնել `Visitor`-ի հիշատակումները կամ դարձնել «պատմական» բացատրություն։
- [ ] Թարմացնել ներկա վիճակը. codegen-ը մասնակի scalar իրականացում է, runtime-ը՝ արդեն նույն պրոյեկտում։
- [ ] Ծրագրի ծառում ավելացնել `ircodegen.*`, `runtimeabi.*`, `runtime/`-ի իրական բովանդակությունը։

#### ch04 — AST

- [ ] Ստուգել բոլոր code snippet-ները `ast.hxx`-ի դեմ. մասնավորապես `Node`, `Type`, `ArrayType`, `For`։
- [ ] `resolveVariable()`-ի պատկերավոր snippet-ը համապատասխանեցնել իրական `resolve(const Variable&)` կոդին կամ նշել որպես պարզեցված օրինակ։
- [ ] Թարմացնել թեստերի նկարագրությունը և օրինակների քանակը։

#### ch05 — Շարահյուսական վերլուծություն

- [ ] 19 → 21 օրինակ (կամ դինամիկ հաշվարկ)։
- [ ] Ստուգել, որ բոլոր `cerasus` բլոկները parse են լինում. ցանկալի է ավտոմատ ստուգում ավելացնել։

#### ch06 — Իմաստային վերլուծություն

- [ ] Builtin-ների ցանկը՝ 6 հատ, `Print(TEXT)`, `STR(REAL|BOOL)`, `LEN(TEXT|array)`։
- [ ] `remember()` → `cacheType()` անվանումը։
- [ ] `resolveVariable()`-ի նկարագրությունը համապատասխանեցնել կոդին կամ վերականգնել այդպիսի մեթոդ։
- [ ] Հստակեցնել երեք փուլերի անվանումները (`NameDeclarationPass`, `NameResolutionPass`, `TypeCheckingPass`)։

#### ch07 — LLVM և կոդի գեներացիա

Այս գլուխը պետք է դառնա հիմնական տեխնիկական գլուխը։

- [ ] Պահել սկզբի `ex00`/`ex01` ներածությունը որպես LLVM-ի warm-up։
- [ ] Ավելացնել `LLVMContext`/`Module`/`IRBuilder`/target/DataLayout/RuntimeAbi բաժինը։
- [ ] Նկարագրել ABI աղյուսակը (`REAL → double`, `BOOL → i1`, `TEXT → %avium.text*`, array → `ptr`, TEXT result → առաջին `ptr`)։
- [ ] Նկարագրել frame-ը, entry/body/cleanup block-երը, default արժեքները։
- [ ] Scalar արտահայտություններ, short-circuit, `\`, `MOD`, `^`։
- [ ] `IF`/`WHILE`/`FOR` block-երը և `FOR`-ի քայլի նշանը։
- [ ] User calls, forward/recursion, TEXT result ABI։
- [ ] Տեքստի ownership-ը՝ literal/borrowed/owned, copy/move, cleanup, self-assignment։
- [ ] Զանգվածները՝ descriptor, element access, `TEXT` array, parameter by reference։
- [ ] CLI, object file, runtime link, verifier, վերջնական executable։
- [ ] Ամեն բաժնի կոդը՝ իրական `src/ircodegen.cxx`-ից, ոչ հորինված օրինակ։

#### ch08 — Գործարկում և օրինակներ

- [ ] Build prerequisite-ներ (CMake, LLVM 23, Catch2, C17 compiler, z3/LLVM linking)։
- [ ] `prunus` CLI-ի և `--emit-*` ռեժիմների նկարագրությունը։
- [ ] Ամբողջական օրինակներ՝ Hello World, GCD, IsPrime, text, arrays, input։
- [ ] Runtime սխալների օրինակներ և exit code-ներ։
- [ ] Sanitizer-ներով ստուգման հրահանգներ։

#### ch09 — Լեզվի ընդլայնման նախագծեր

Գրել 10–12 նախագիծ՝ ըստ բարդության, օրինակ.

- [ ] `LET`-ը դարձնել ոչ պարտադիր։
- [ ] `_` տողի շարունակության նիշ։
- [ ] `DO ... LOOP UNTIL` / `REPEAT ... UNTIL`։
- [ ] `SELECT CASE`։
- [ ] `CONST` և հաստատունների ծալում։
- [ ] Տողային escape-ներ և Unicode-ի ճիշտ մշակում։
- [ ] Բազմաչափ զանգվածներ։
- [ ] Ֆայլային I/O (`OPEN`/`READ`/`WRITE`/`CLOSE`)։
- [ ] Մոդուլներ/`IMPORT`։
- [ ] Ստանդարտ գրադարան և ավելի շատ builtin-ներ։
- [ ] REPL/interpreter backend։
- [ ] LLVM optimization pipeline և JIT։
- [ ] Debug info/source maps։
- [ ] Runtime error objects/stack trace, GC vs ownership։

#### Հրատարակչական նյութեր

- [ ] `book/publish/cerasus.xml`-ը համապատասխանեցնել ընթացիկ լեզվին. հանել ապագա բառերը կամ նշել որպես մեկնաբանություն, ուղղել `*.bal` → `*.bas`, identifier regex-ը՝ առանց `_`-ի (քանի դեռ `_`-ն ընդլայնում է)։
- [ ] `book/publish/ebook-metadata.yaml`-ում վերնագիրը դարձնել «Կոմպիլյատոր», ենթավերնագիրը՝ «ծրագրավորման լեզվի իրականացումը որպես մի մեծ վարժություն»։
- [ ] `book/Taskfile.yaml`-ում ավելացնել build/check task՝ chapter-ների ամբողջականության և `cerasus` բլոկների parse-ի ստուգմամբ։
- [ ] Ստուգել PDF build-ը (`task`), ներառյալ հայկական տառատեսակները։

## 4. Առաջարկվող հերթականություն

```text
M0  Կանաչ baseline
 │
 ├── M1  Runtime ABI + թեստեր        (կարելի է զուգահեռ)
 │
 └── M2  Scalar codegen
      │
      ├── M3  Control flow + calls
      │    │
      │    ├── M4  Text + builtins + ownership
      │    │    │
      │    │    └── M5  Arrays
      │    │         │
      │    │         └── M6  CLI + object/link + e2e
      │    │              │
      │    │              └── M7  Book ch07–ch09
      │    │
      │    └── (M4/M5-ի հետ զուգահեռ՝ ch07-ի բաժինները)
      │
      └── (M1-ը կարող է սկսվել M2-ից առաջ կամ զուգահեռ)
```

## 5. Առաջին երեք կոնկրետ քայլերը

1. ✅ **M0-ը.** ուղղված է `symbols_test`-ը, terminator-ի ստուգումը, `clang-format`-ը. `ctest`-ը կանաչ է։ Մնում է դատարկ ենթածրագրի regression թեստը և Release build-ը։
2. ✅ **M1-ի առաջին կտորը.** `avium_text_copy_assign`-ը, ABI declaration-ը և runtime թեստերը կան։
3. ✅ **M2-ի scalar և M3-ի control-flow մասերը.** `Storage`/`RValue`, entry/body/cleanup block-երը, scalar lowering-ը և `IF`/`WHILE`/`FOR`-ը իրականացված են։ Հաջորդ քայլը՝ M3-ի scalar user call-երը՝ ըստ `ir-codegen-plan.md`-ի Փուլ 5-ի պլանի։

## 6. Բաց հարցեր, որոնք պետք է պատասխանել մինչև M2-ը

1. **`Print`-ը.** Մնում ենք խիստ `Print(TEXT)`-ի՞ն, թե՞ թույլատրում ենք `Print(REAL|BOOL|TEXT)` overload։ Առաջարկը՝ խիստ տարբերակը, քանի որ այն արդեն սահմանված է `specs/00-language.md`-ում և runtime-ի design-ում։
2. **Զանգվածի չափը.** Ընդունում ենք truncation-ը՝ `2.5`-ը դառնում է 2 տարր, իսկ `0.5`-ը՝ սխալ, որովհետև ամբողջ մասը 0 է։
3. **Օրինակների կարգավիճակը.** Ո՞ր `examples/caseXX.bas`-երն են համարվում վավեր, որոնք՝ միտումնավոր սխալ։ Առաջարկը՝ ֆիզիկապես բաժանել `valid/` և `invalid/` և յուրաքանչյուրի համար ունենալ expected արդյունք/ախտորոշում։
4. **LLVM-ի նվազագույն տարբերակը.** Մնում ենք 23.x-ի՞ն, թե՞ ցանկանում ենք 20+ աջակցություն։ Առաջարկը՝ 23.x՝ որպես պաշտոնական, CI-ում ամրագրված։

## 7. «Ավարտված» համարելու չափանիշները

- [ ] `cmake --build build` և `ctest`-ը կանաչ են՝ առանց Debug assertion-ների։
- [ ] Բոլոր վավեր Կեռաս ծրագրերը (ներառյալ text/array/input) կոմպիլացվում, կապակցվում և աշխատում են native executable-ով։
- [ ] Սխալ ծրագրերը տալիս են կանխատեսելի ախտորոշում՝ ճիշտ տողով, և չեն հասնում codegen-ին։
- [ ] Runtime սխալները (չափ, ինդեքս, `NUM`, I/O) ավարտում են ծրագիրը ոչ զրոյական կոդով և stderr-ով։
- [ ] Text/array ownership-ը անցնում է ASan/LSan-ով բոլոր կատարման ուղիներում։
- [ ] `book/ch07`, `ch08`, `ch09`-ը ավարտված են, և գրքի բոլոր `cerasus` օրինակները համապատասխանում են ընթացիկ լեզվին։
- [ ] `specs/`, `README`, `AGENTS.md` և `ir-codegen-plan.md`-ը համապատասխանում են կոդին։
