# LLVM IR գեներացիայի աշխատանքային պլան

## Նպատակը

Սեմանտիկորեն վավեր `Program` AST-ից կառուցել ստուգված LLVM IR։ Գեներատորը
օգտագործում է նույն `SymbolTable`-ն ու `SemanticModel`-ը, որոնցով ծրագիրը
վերլուծվել է, և չի կրկնում անունների լուծումն ու տիպերի ստուգումը։

Առաջին ամբողջական արդյունքը ընթեռնելի `.ll` ֆայլն է։ Object file-ի ստեղծումը,
runtime-ի հետ կապակցումն ու executable-ի գործարկումը հաջորդում են ամբողջ լեզվի
վավեր IR գեներացիային։ Ամեն փուլ ավարտվում է աշխատող build-ով և թեստերով։

```text
Scanner → Parser → AST → SemanticAnalyzer
                         ↓
            SymbolTable + SemanticModel
                         ↓
                  LLVM IR Generator
                         ↓
                llvm::verifyModule
                         ↓
                  .ll / object file
                         ↓
                 avium-runtime
```

## Հիմնական պլան

> Այս բաժինը IRCodeGen-ի կարճ, գործնական քարտեզն է։ Առանձին
> lowering-ների մանրամասն նկարագրությունը՝ ստորև «Իրականացման փուլերը»
> բաժնում։

### 1. Սահմանը և արդյունքը

- **Մուտք.** semantic-որեն վավեր `Program` + `SymbolTable` + `SemanticModel`։
- **Ելք.** `llvm::verifyModule()`-ով ստուգված `llvm::Module`։
- **Այս բլոկում չեն.** object file-ի ստեղծումը, runtime-ի հետ link-ը, CLI-ն և
  executable-ը. դրանք Փուլ 8-ն են։
- Ամեն ենթափուլ ավարտվում է աշխատող build-ով, `ctest`-ով և վավեր IR-ով։

### 2. Կոդի ներքին ճարտարապետությունը

`IRCodeGen`-ը պետք է ունենա ոչ թե մեկ մեծ `emit()` ֆունկցիա, այլ հստակ
վիճակ և փոքր օժանդակ մեխանիզմներ.

```text
IRCodeGen
├── module / builder / runtime / context
├── functions: SymbolId → llvm::Function*
├── current frame: FunctionFrame*
├── text literal cache
└── helpers
    ├── allocaInEntry(type, name)
    ├── defaultValue(const Type&)
    ├── constantText(std::string_view)
    ├── fail(const Node&, message)
    └── emitCleanup()
```

`FunctionFrame`՝ մեկ ենթածրագրի ամբողջ վիճակը.

```text
FunctionFrame
├── llvm::Function* function
├── SymbolId subroutine
├── entry block / body block / cleanup block
├── SymbolId → Storage
├── destructible locals and temporaries
├── scalar return slot
├── text result pointer (TEXT function-ի դեպքում)
└── current return type
```

`Storage`՝ փոփոխականի ֆիզիկական տեղը.

```text
Storage
├── llvm::AllocaInst* slot
├── const Type* type
├── VariableStorage kind   // Local, Parameter, ForVariable
├── bool destroy           // local TEXT/array-ը cleanup-ում ոչնչացնե՞լ
└── bool borrowedArray     // parameter-ը չի ոչնչացվում
```

`RValue`՝ արտահայտության արդյունքը.

```text
RValue
├── llvm::Value* value
├── const Type* type
├── Kind { Scalar, Text, Array }
└── bool owned             // միայն TEXT-ի համար
```

Կարևոր կանոններ.

- Scalar-ը վերադարձվում է LLVM արժեքով (`double`, `i1`)։
- `TEXT`-ը՝ `%avium.text*` storage-ի pointer-ով. `owned` դրոշը որոշում է՝
  արդյոք արտահայտության ավարտից հետո պետք է `avium_text_destroy`։
- Զանգվածը՝ `avium_array*` descriptor-ի pointer-ով. այն borrowed է, եթե
  պարամետր է, և local, եթե `DIM`-ով է ստեղծվել։
- Բոլոր `alloca`-ները՝ entry block-ում. դա կանխում է loop-ի մեջ stack-ի
  աճը և cleanup-ը դարձնում է կանխատեսելի։

### 3. Իրականացման կտորները

| # | Կտոր | Ինչ է ներառում | Ընդունման թեստ |
|---|---|---|---|
| 1 | Frame և default արժեքներ | entry/body/cleanup block, parameter storage, return slot, `REAL 0.0`, `BOOL false`, դատարկ `TEXT`, `null` array | դատարկ `Main`, պարամետրեր, cleanup առանց crash-ի |
| 2 | Scalar արտահայտություններ և `LET` | `Number`, `Boolean`, `Variable`, `Unary`, `Binary`, scalar `LET`, scalar `RETURN` | թվաբանություն, համեմատություն, `NOT`, short-circuit, early return |
| 3 | Կառավարման հոսք | `IF`/`ELSEIF`/`ELSE`, `WHILE`, `FOR`, բոլոր `RETURN`-ները cleanup-ով | nested block-եր, դատարկ մարմիններ, դրական/բացասական `STEP` |
| 4 | User subroutine-ներ | `CALL`, `Apply`, scalar արգումենտների փոխանցում, forward/recursive calls; `TEXT` result ABI-ն՝ հետագա `TEXT` փուլում | recursion, mutual calls, բազմաթիվ արգումենտներ, բացակայող binding-ների անվտանգ `Error` |
| 5 | `TEXT` և builtin-ներ | literal-ի global handle, local/parameter/result ownership, `&`, համեմատություն, `Print`, `Input`, `NUM`, `STR`, `LEN` | Hello World, overwrite/self-assignment, loop-ի մեջ temporary-ներ |
| 6 | Զանգվածներ | descriptor, `DIM`, `a[i]`, `LEN(array)`, `TEXT` array, by-reference parameter, կրկնվող `DIM` | բոլոր element type-երը, սահմանային index, array mutation |
| 7 | Կայունացում | unsupported node-երի error path, բացակայող semantic binding-ներ, verifier, ownership-ի եզրեր | `verifyModule`, ASan/LSan, negative tests |

Յուրաքանչյուր կտորից հետո `book/ch07-llvm-ir.md`-ում ավելացվում է
համապատասխան բաժինը։ Գիրքը չի գրվում վերջում առանձին։

### 4. Հանգույցների mapping-ը

| AST | Lowering-ի էությունը |
|---|---|
| `Program` | `generate()`-ի մուտքն է. ենթածրագրերը հայտարարվում են, հետո՝ մարմինները |
| `Subroutine` | `FunctionFrame`, entry/body/cleanup, parameter-ների պատճենում, result slot |
| `Sequence` | հաջորդական `emit`՝ terminator-ից հետո հրաման չավելացնելով |
| `Dim` | local storage-ի վերականգնում. scalar-ը՝ default, text-ը՝ դատարկ, array-ը՝ destroy + create |
| `Let` | scalar store; text-ը՝ move/copy-assign; array element-ը՝ accessor + store/move |
| `If` / `IfBranch` | condition/then/next/merge block-եր |
| `While` | condition/body/exit block-եր |
| `For` | begin/end/step-ը մեկ անգամ, counter slot, դրական/բացասական քայլի condition |
| `Call` | procedure call՝ առանց արդյունքի |
| `Return` | scalar-ը՝ return slot, text-ը՝ result pointer, ապա branch cleanup |
| `Boolean`, `Number` | համապատասխան LLVM constant |
| `Text` | global `%avium.text` handle՝ `owned = false` |
| `Variable` | storage-ից load կամ text/array pointer |
| `Unary` | `fneg`, `xor i1 true` կամ no-op |
| `Binary` | թվաբանություն, `fcmp`/`icmp`, `avium_text_compare`, `Index`-ի accessor |
| `Apply` | user function call կամ builtin runtime call |
| `Index` | `avium_*_array_at`; `TEXT`-ի դեպքում՝ element pointer |

### 5. ABI-ի հիշեցում

| Կեռաս | LLVM | Նշում |
|---|---|---|
| `REAL` | `double` | պարամետր և վերադարձ |
| `BOOL` | `i1` | պարամետր և վերադարձ |
| `TEXT` | `ptr` | `%avium.text` storage-ի հասցե |
| զանգված | `ptr` | borrowed `avium_array*` |
| procedure | `void` | արժեք չի վերադարձնում |
| `TEXT` function | `void` | առաջին `ptr` պարամետրը result storage-ն է |

`%avium.text`-ը ունի `{ ptr data, size_t length, i8 owned }` layout։
`owned`-ը C ABI-ում մեկ բայթ է, ոչ `i1`։ Զանգվածի `BOOL` element-ը C
սահմանին նույնպես պետք է կարդալ/գրել `i8`-ով, ապա փոխարկել `i1`-ի։

### 6. Ownership-ի և cleanup-ի հիմնական կանոնները

1. Entry block-ում բոլոր slot-երը ստանում են անվտանգ default արժեք։
2. `TEXT` parameter-ը entry-ում պատճենվում է local storage-ում
   (`avium_text_copy`) և cleanup-ում ոչնչացվում է։
3. `TEXT` local-ը cleanup-ում ոչնչացվում է՝ անկախ նրանից՝ owned է, թե
   borrowed. `avium_text_destroy`-ը borrowed-ի համար no-op է։
4. Borrowed արժեքը գոյություն ունեցող storage-ին վերագրելիս՝
   `avium_text_copy_assign`, owned temporary-ն՝ `avium_text_move_assign`։
5. `TEXT` temporary-ն օգտագործելուց անմիջապես հետո release-վում է. cleanup-ը
   զբաղվում է միայն named local/parameter-ներով, ոչ temporary-ներով։
6. `TEXT` function-ի result storage-ը պատկանում է caller-ին. callee-ն այն
   cleanup-ում չի ոչնչացնում, այլ միայն move/copy է անում վերադարձի պահին։
7. Local array-ը cleanup-ում ոչնչացվում է, borrowed array parameter-ը՝ ոչ։
8. Բոլոր `RETURN`-ները branch են անում ընդհանուր cleanup block, որտեղից
   հետո կատարվում է scalar `ret` կամ `ret void`։
9. Terminator ունեցող block-ում այլևս հրահանգ չի ավելացվում. ստուգումը՝
   `block->empty() || !block->back().isTerminator()`։

### 7. Թեստերի մատրիցը

| Մակարդակ | Ինչ ենք ստուգում |
|---|---|
| Unit | `IRCodeGen`-ի կոնկրետ հանգույցի signature-ը, block-երը, runtime call-երը |
| Structural | `verifyModule`, function count, block count, PHI, branch-եր, attribute-ներ |
| Negative | unsupported node, բացակայող binding, invalid IR, runtime-ի սահմանային դեպքեր |
| End-to-end | `.bas → .ll → .o → runtime link → executable`՝ սպասված stdout/stderr/exit |
| Sanitizer | text/array ownership-ի բոլոր ուղիները ASan/LSan-ով |

Մեծ IR snapshot-ներ չեն օգտագործվում. նախընտրելի են verifier-ը, կառուցվածքային
ստուգումները և փոքր, կայուն IR հատվածները։

### 8. Ավարտվածության չափանիշը

- Բոլոր վավեր Կեռաս ծրագրերը, ներառյալ text/array/input-ը, ստանում են վավեր
  IR և հասնում են execution փուլին։
- Codegen-ում չկա «unsupported» ճյուղ վավեր AST հանգույցների համար։
- Բոլոր `RETURN`-ները, loop-երը, nested block-երը անցնում են verifier-ով և
  չեն կուտակում temporary ownership։
- Text/array ownership-ը մաքուր է ASan/LSan-ով։
- `book/ch07-llvm-ir.md`-ը համապատասխանում է իրականացմանը։

### 9. Ռիսկեր և բաց հարցեր

- `TEXT` temporary-ների կյանքը loop-երում. release-ը պետք է լինի
  օգտագործումից անմիջապես հետո, ոչ միայն cleanup-ում։
- `TEXT` self-assignment և array element-ի overwrite. `copy_assign`-ը
  պետք է լինի առաջին ընտրությունը։
- `BOOL` array-ի `i1`/`i8` տարբերությունը C ABI-ի սահմանին։
- `TEXT` function-ի result storage-ը՝ caller-ի temporary, ոչ callee-ի local։
- `FOR`-ի counter-ի փոփոխումը մարմնում. condition-ը և increment-ը պետք է
  օգտագործեն ընթացիկ արժեքը։
- Կրկնվող `DIM`-ը loop-ում. array/text-ի հին արժեքը պետք է ոչնչացվի մինչև
  նորը ստեղծելը։
- `Print`-ի strict `TEXT` կամ overload որոշումը ազդում է builtin-ների
  lowering-ի վրա. նախընտրելի է strict տարբերակը։

## Ներկա վիճակը

Frontend-ը և runtime-ը պատրաստ են backend-ի հետ ինտեգրմանը․

- Parser-ը կառուցում է ամբողջ լեզուն ներկայացնող AST։
- `SemanticAnalyzer`-ը լուծում է անուններն ու տիպերը, ստուգում է կանչերը,
  control flow-ն ու `RETURN`-ը և լրացնում `SemanticModel`-ը։
- `SymbolTable`-ը պահում է ենթածրագրերի ստորագրություններն ու local, parameter և
  `FOR` փոփոխականների storage դերը։
- `avium-runtime`-ը առանձին C17 static library է և իրականացնում է տեքստերը,
  զանգվածները, I/O-ն, `NUM`, `STR`, `LEN` ու runtime սխալները։ Տեքստի
  համար կա նաև `avium_text_copy_assign`-ը, իսկ runtime-ի text/array/IO/error
  ուղիները ծածկված են առանձին C թեստերով և անցնում են ASan/LSan-ով։
- CMake-ը գտնում և կապում է LLVM Core/Support-ը compiler-ի ու test executable-ի
  հետ։ `AVIUM_SANITIZE` option-ով հասանելի է sanitizer build-ը։

`IRCodeGen`-ի հիմքը նույնպես պատրաստ է․

- Constructor-ն ընդունում է `LLVMContext`, `Program`, `SymbolTable` և
  `SemanticModel`։
- `generate()`-ը վերադարձնում է
  `std::expected<std::unique_ptr<llvm::Module>, Error>`։ Codegen-ի ձախողումը չի
  ընդհատում process-ը, այլ վերադարձվում է source line-ով և հաղորդագրությամբ։
- Module-ը ստանում է host target triple և վերջում անցնում է
  `llvm::verifyModule()`։ Verification-ի ձախողումը նույնպես վերադարձվում է որպես
  `Error`։
- Host `TargetMachine`-ից ստացվում և module-ում պահպանվում է target-ի ճիշտ
  `DataLayout`-ը։
- `RuntimeAbi`-ն սահմանում է `%avium.text` storage type-ը և
  `runtime/include/*.h`-ի բոլոր C function declaration-ները։ `size_t`-ի LLVM
  տիպը վերցվում է `DataLayout`-ից։
- C/LLVM ABI integration test-ը համեմատում է `avium_text`-ի դաշտերի offset-ները,
  չափն ու alignment-ը։
- Բոլոր user subroutine-ները նախապես հայտարարվում են
  `avium.subroutine.<SymbolId>` անունով, ապա գեներացվում են մարմինները։ Այդ
  հերթականությունն արդեն հիմք է forward և recursive կանչերի համար։
- Ստորագրությունների սկզբնական mapping-ը պատրաստ է՝ `REAL → double`,
  `BOOL → i1`, `TEXT/array → ptr`, procedure → `void`, իսկ `TEXT` վերադարձնող
  ֆունկցիայի result storage-ը առաջին `ptr` պարամետրն է։
- Semantic model-ի entry point-ից գեներացվում է C ABI-ի `i32 @main()` wrapper-ը։
- Statement/expression dispatch-ը պատրաստ է։ Դեռ չիրականացված AST հանգույցը
  վերադարձնում է `Error`, ոչ թե կանչում `llvm::report_fatal_error()`։
- Թեստերը ծածկում են դատարկ `Main`-ը, մի քանի ենթածրագրի նախնական հայտարարումը,
  C entry point-ը, module verification-ը և unsupported հանգույցի error path-ը։
- Դատարկ `Main`-ի block terminator-ի assertion-ը ուղղված է. block-ում հրահանգ
  ավելացնելուց առաջ ստուգվում է `empty()`/`isTerminator()` վիճակը։
- `FunctionFrame`-ը, `Storage`-ը և `RValue`-ն ապահովում են ենթածրագրի վիճակը,
  scalar slot-երը, entry/body/cleanup block-երը և կենտրոնացված default արժեքները։
- Scalar պարամետրերն ու local-ները ստանում են slot entry-ում, scalar `DIM`-ը՝
  default initialization, իսկ scalar ֆունկցիան՝ return slot։
- Իրականացված են scalar `LET`-ը, scalar `RETURN`-ը cleanup-ով, `Number`-ը,
  `Boolean`-ը, `Variable`-ը, unary `+`/`-`/`NOT`-ը, թվաբանությունը,
  համեմատությունները և `AND`/`OR` short-circuit-ը։
- Իրականացված են scalar `IF`/`ELSEIF`/`ELSE`-ը, `WHILE`-ը և `FOR`-ը՝
  nested/early-return աջակցությամբ և միակ cleanup-ով։
- `prunus.lli.scalar` և `prunus.lli.controlflow` CTest-երը `lli`-ով կատարում են
  scalar և control-flow ծրագրեր, իսկ `codegen_execution_test.cxx`-ը MCJIT-ով
  ստուգում է իրական արժեքները։
- Հաջող pipeline-ի դեպքում CLI-ն LLVM IR-ը տպում է `stdout`, իսկ codegen-ի սխալի
  դեպքում հաղորդագրությունը՝ `stderr` և ավարտվում է `EXIT_FAILURE`-ով։

M0-ն (կանաչ build/test), M1-ը (runtime ABI, `avium_text_copy_assign` և
runtime թեստեր), M2-ի scalar մասը և Փուլ 4-ի scalar control flow-ը ավարտված են։
Ընթացիկ baseline-ը՝ `ctest` 9/9 (`prunus.tests`, `prunus.lli.scalar`,
`prunus.lli.controlflow`, `prunus.lli.calls` և հինգ runtime թեստ)։ Text/array storage-ը, user
subroutine-ների `CALL`/`Apply`-ը և `TEXT` վերադարձը դեռ վերադարձնում են
բացահայտ `Error`։ Հաջորդը Փուլ 5-ն է՝ user subroutine-ների scalar կանչերը.
մանրամասն պլանը՝ ստորև։ `book/ch07-llvm-ir.md`-ը լրացվում է implementation-ին
զուգահեռ։

## Անփոփոխ նախագծային պայմանագրեր

### Semantic analysis-ի սահմանը

- Codegen-ը կանչվում է միայն հաջող semantic analysis-ից հետո՝ նույն
  `SymbolTable`-ով և `SemanticModel`-ով։
- Անունների լուծումը, տիպերի ստուգումը, `Main`-ի գոյությունն ու ստորագրությունների
  վավերությունը semantic analyzer-ի պատասխանատվությունն են և codegen-ում չեն
  կրկնվում։
- AST node-երը, variable storage-ները, callee-ները և entry point-ը ընտրվում են
  `SymbolId`-ով, ոչ անունով lookup անելով։
- Հաջող analysis-ից հետո օգտագործվող ամեն expression ունի կոնկրետ տիպ։ Անհնար
  enum ճյուղերը կարող են ավարտվել `std::unreachable()`-ով։
- Array/scalar և function/procedure տարբերակումները semantic ստուգումներ չեն․
  դրանք ընտրում են արդեն վավեր հանգույցի LLVM ներկայացումը։

### Codegen-ի սխալները

- Չիրականացված lowering-ը, անհայտ ներքին function-ը և verifier-ի ձախողումը
  վերադարձվում են `std::unexpected(Error{line, message})`-ով։
- Codegen-ը չի օգտագործում `llvm::report_fatal_error()` և չի ավարտում ամբողջ
  process-ը։
- Վերադարձվող `Error`-ը compiler-ի pipeline-ի սխալն է, ոչ Կեռասի նոր semantic
  diagnostic։

### Կեռասի ենթածրագրերի ABI-ն

- `REAL` պարամետրն ու վերադարձվող արժեքը LLVM `double` են։
- `BOOL` պարամետրն ու վերադարձվող արժեքը LLVM `i1` են։
- `TEXT` պարամետրը storage-ի `ptr` է։ Callee-ն entry block-ում
  `avium_text_copy`-ով ստեղծում է անկախ տեղային պատճեն՝ պահպանելով value
  semantics-ը։
- `TEXT` վերադարձնող ֆունկցիան LLVM-ում վերադարձնում է `void` և առաջին
  պարամետրով ստանում caller-ի հատկացրած `avium_text* result` storage-ը։ Սա
  Կեռասի բացահայտ ABI-ն է, ոչ LLVM `sret`։
- Array parameter-ը borrowed `avium_array*` է և callee-ում չի ոչնչացվում։

### Runtime ABI-ն և LLVM տիպերը

Runtime հայտարարությունները ճշգրտորեն կրկնում են `runtime/include/*.h`-ի C ABI-ն։
`avium_text`-ը երբեք արժեքով չի փոխանցվում կամ վերադարձվում․ input text-երը
pointer-ներ են, իսկ նոր text ստեղծող գործողությունները առաջին
`avium_text* result` պարամետրով գրում են արդյունքը։

| Կեռաս | LLVM հաշվարկային տիպ | Storage/runtime |
| --- | --- | --- |
| `REAL` | `double` | `double` |
| `BOOL` | `i1` | C ABI սահմանին՝ `bool`-ին համապատասխան |
| `TEXT` | հասցեով կառավարվող `%avium.text = type { ptr, iN, i8 }` | `avium_text` |
| զանգված | `ptr` | opaque `avium_array*` |
| procedure | `void` | `void` |
| `REAL`/`BOOL` function | համապատասխան scalar | անմիջական return value |
| `TEXT` function | `void` | առաջին `ptr result` պարամետր |

`%avium.text`-ը named, ոչ packed կառուցվածք է։ Դաշտերն են `data`, `length` և
`owned`, իսկ `iN`-ը target-ի C ABI-ի `size_t` լայնությունն ունի։ Struct layout-ը,
չափը և alignment-ը որոշվում են `DataLayout`-ով և հաստատվում C/LLVM ABI
integration test-ով։ Դաշտերը հասցեագրվում են typed GEP-ով։

### Ownership և lifecycle

- Text literal-ը borrowed է։ `Input`, `STR`, concatenation և text-returning
  function-ը owned արժեք են ստեղծում։
- Borrowed text-ը գոյություն ունեցող storage-ին վերագրելիս օգտագործվում է
  `avium_text_copy_assign`, դատարկ storage-ում պատճենելիս՝ `avium_text_copy`,
  owned temporary-ն փոխանցելիս՝ `avium_text_move_assign`։
- Ամեն owned local կամ temporary ոչնչացվում է ճիշտ մեկ անգամ։ Բոլոր `RETURN`-ները
  անցնում են ընդհանուր cleanup epilogue-ով։
- Array slot-ը ստեղծվում է entry block-ում, բայց allocation-ը կատարվում է հենց
  `DIM`-ի կատարման պահին։ Կրկնվող `DIM`-ը նախ ոչնչացնում է հին array-ը։
- Local array-ը ոչնչացվում է ենթածրագրից դուրս գալու ժամանակ, borrowed array
  parameter-ը՝ ոչ։

### Builtin-ների ինքնությունը

Semantic analyzer-ը ճանաչում է `Print`, `Input`, `NUM`, `STR` և `LEN`
builtin-ները, ներառյալ `STR(BOOL)` և `LEN(TEXT|array)` տարբերակները։ Անունները
վերապահված են, իսկ կանչը `SymbolId`-ով կապվում է `SubroutineSymbol`-ին։ Այդ
symbol-ի `builtin` դրոշն ու canonical անունը բավարար են lowering-ի ընտրության
համար, ուստի նույն տեղեկությունը կրկնող առանձին enum չի պահվում։

## Իրականացման փուլերը

### Փուլ 1․ target layout և `RuntimeAbi` (ավարտված)

- Module-ի target triple-ի հետ սահմանել ճիշտ data layout-ը։
- Իրականացնել `RuntimeAbi`-ն՝ `%avium.text` type-ով և բոլոր
  `runtime/include/*.h` function declaration-ներով։
- `DataLayout`-ից ստանալ `size_t`-ի LLVM type-ը և `%avium.text`-ի layout-ը։
- Ավելացնել C/LLVM ABI integration test՝ field offset-ների, struct size-ի և
  alignment-ի համար։
- Թեստերով ամրագրել builtin անունների վերապահված լինելը և signature-ները։

### Փուլ 2․ subroutine frame և storage (մասնակի՝ scalar)

_Իրականացված են `FunctionFrame`-ը, scalar slot-երը, entry/body/cleanup block-երը
և scalar return slot-ը։ `TEXT` պատճենումը, borrowed array պարամետրերը և
ոչ-scalar ստորագրությունների ամբողջական թեստերը դեռ բաց են։_

- Պահել `SymbolId → llvm::Function*` և ընթացիկ ենթածրագրի
  `SymbolId → Storage` քարտեզները։
- Entry block-ում ստեղծել parameter, local և `FOR` variable slot-երը։
- Սկզբնարժեքավորել storage-ը՝ `FALSE`, `0.0`, դատարկ text և `null` array։
- `REAL`/`BOOL` parameter-ները պահել արժեքով, `TEXT` parameter-ը պատճենել, array
  parameter-ը պահել borrowed reference-ով։
- Ստեղծել return storage և ընդհանուր cleanup block։ Scalar function-ը cleanup-ից
  հետո կատարում է `ret value`, procedure-ն ու `TEXT` function-ը՝ `ret void`։
- Թեստավորել procedure, scalar/text/array parameter-ները, return type-երը,
  forward declaration-ը և recursion-ը։

### Փուլ 3․ scalar արտահայտություններ և `LET` (մասնակի՝ scalar)

_Իրականացված են `BOOL`/`REAL` literal-ները, scalar variable load-ը, scalar
`LET`-ը, unary և թվաբանական գործողությունները, համեմատությունները և
`AND`/`OR` short-circuit-ը։ Text literal-ը տեղափոխված է Փուլ 6։_

- Գեներացնել `BOOL`, `REAL` և text literal-ները։ Text literal-ի բայթերը պահել
  private constant storage-ում և կազմել borrowed `%avium.text` handle։
- Իրականացնել scalar variable load-ը և scalar `LET` store-ը։
- Իրականացնել unary `+`, `-`, `NOT` և թվաբանական գործողությունները։ `/`-ը
  floating-point բաժանում է, `\`-ը՝ դեպի զրո կլորացված քանորդ, `MOD`-ը՝
  մնացորդ, `^`-ը՝ `pow` կանչ։
- Իրականացնել numeric և boolean equality/comparison-ները։
- Առանձին թեստերով ամրագրել `\`, `MOD`, `^`, `NaN`, infinity և signed zero
  վարքը։

### Փուլ 4․ control flow (ավարտված՝ scalar)

_`AND`/`OR` short-circuit-ը, `IF`/`ELSEIF`/`ELSE`-ը, `WHILE`-ը և `FOR`-ը
իրականացված են. ստորև՝ մանրամասն պլանը։_

- `IF`/`ELSEIF`/`ELSE`-ի համար կառուցել condition, branch և merge block-եր։
- `WHILE`-ի համար կառուցել condition, body և exit block-եր։
- `AND` և `OR` գործողությունները գեներացնել short-circuit branch-երով ու PHI
  արժեքով։
- `FOR`-ի begin, end և step expression-ները հաշվարկել մեկ անգամ։ Դրական քայլի
  դեպքում կիրառել `<=`, բացասականի դեպքում՝ `>=`։
- Ճիշտ մշակել արդեն terminator ունեցող block-երը և early return-ը։
- Թեստավորել nested control flow-ը, դատարկ branch-երը և loop body-ները։

#### Կառավարման հոսքի մանրամասն պլան (Փուլ 1)

_Կարգավիճակ (2026-12-04). Քայլ 0-7-ը կատարված են. baseline-ը՝ 8/8, harness-ը՝
`tests/test_codegen.hxx`-ում, `ircodegen`-ում ավելացված են `createBlock`,
`emitScalar`, `emitCondition`, `emitReal`, `branchIfOpen` և
`markUnreachableIfDead` helper-ները, `IF`/`ELSEIF`/`ELSE`-ը՝
condition/then/next/merge block-երով, `WHILE`-ը՝ condition/body/exit
block-երով, իսկ `FOR`-ը՝ մեկանգամյա bounds-երով և lazy increment block-ով։
`RETURN`-ի բոլոր ուղիները ստուգված են մեկ cleanup-ով և մեկ `ret`-ով։
MCJIT execution թեստերը և `prunus.lli.controlflow`-ը անցնում են։
Փուլ 1-ը փակված է. հաջորդը Փուլ 5-ն է՝ user subroutine-ների կանչերը
(ընթացիկ բաժանմամբ՝ «Փուլ 2. User subroutine-ներ»)։_

##### Նպատակ և սահման

Իրականացնել scalar արժեքներով աշխատող `IF`/`ELSEIF`/`ELSE`, `WHILE` և `FOR`
հանգույցների LLVM IR lowering-ը՝ ճիշտ `RETURN`/cleanup փոխազդեցությամբ։

Փուլում **չեն** մտնում՝

- `TEXT`/զանգվածների lowering-ը,
- user subroutine-ների `CALL`/`Apply`-ը,
- builtin-ները,
- նոր լեզվական semantic կանոններ,
- runtime/ABI փոփոխություններ։

AST-ը, parser-ը, semantic-ը և `collectStorage`-ը արդեն ունեն անհրաժեշտ
կառուցվածքը։ Հիմնական աշխատանքը `src/ircodegen.cxx`-ում է։

##### Արդեն առկա հիմքը

- `If`-ը պահում է `IfBranch`-երի vector և optional `_alternative`։
- `While`-ը՝ `_condition` և `_body`։
- `For`-ը՝ `_parameter`, `_begin`, `_end`, `_step` (`Number`) և `_body`։
- `collectStorage`-ը արդեն ռեկուրսիվ անցնում է IF-ի բոլոր ճյուղերով,
  WHILE-ի և FOR-ի մարմիններով, ուստի բոլոր slot-երը կստեղծվեն `entry`-ում։
- `emit(Return&)`-ը գրում է return slot-ում և branch անում `_frame->cleanup`։
- `emitCleanup()`-ը cleanup-ում ստեղծում է միակ `ret`-ը։
- `emit(If&)`, `emit(While&)`, `emit(For&)`-ը ներկա պահին վերադարձնում են
  `unsupportedNode`։

##### Դիզայնի որոշումներ

1. **Մեկ cleanup բոլորի համար.** scalar փուլում loop-երին առանձին cleanup
   պետք չէ. `RETURN`-ը ցանկացած խորությունից branch է անում ընդհանուր
   cleanup, որտեղ կատարվում է միակ `ret`-ը։ Դա ինքնաբերաբար շրջանցում է
   loop-ի increment-ը և մնացած հրամանները։
2. **Մեկ insertion point.** յուրաքանչյուր կառուցվածքից հետո `_builder`-ը
   վերադառնում է `merge`/`exit` block։
3. **Պայմանները՝ BOOL.** `IF`/`ELSEIF`/`WHILE`-ի condition-ը պետք է լինի
   scalar `BOOL` (`i1`)։
4. **FOR-ի սահմանները՝ REAL.** `begin`/`end`-ը պետք է լինեն scalar `REAL`։
5. **FOR-ի `begin`/`end`-ը՝ մեկ անգամ.** երկուսն էլ հաշվարկվում են
   preheader-ում, մինչև counter-ի վերագրումը։ `end`-ը պահվում է որպես SSA
   արժեք, որը dominate է condition block-ը. այն չի վերընթերցվում ամեն
   իտերացիայում։
6. **FOR-ի `step`-ը՝ compile-time.** նշանը որոշվում է `_step->_value`-ով.
   դրականի դեպքում՝ `fcmp ole`, բացասականի դեպքում՝ `fcmp oge`։ Semantic-ը
   զրո step-ը մերժում է։
7. **Դատարկ ճյուղերը/մարմինները վավեր են.** դատարկ `then`/`else`/loop body-ն
   ուղղակի branch է անում հաջորդ block։
8. **Անհասանելի հրամանները բաց թողնել.** եթե IF-ի բոլոր ճյուղերն ու `ELSE`-ն
   վերադարձնում են, `merge`-ը predecessor չի ունենա. այդ block-ում կդրվի
   `unreachable`, և գործող `emit(Sequence)`-ը կդադարեցնի հետագա հրամանների
   գեներացումը։
9. **Loop-ի արժեքները՝ memory slot-երով.** counter-ը և scalar փոփոխականները
   պահվում են `entry`-ի alloca-ներում, ուստի loop-երի համար PHI պետք չէ. PHI-ն
   մնում է միայն short-circuit-ի համար։
10. **Բոլոր alloca-ները՝ entry-ում.** `collectStorage`-ը դա արդեն ապահովում է.
    loop-ի մարմնում `DIM`-ը միայն store է անում ընթացիկ իտերացիայում։

##### Իրականացման քայլերը

###### Քայլ 0. Baseline և թեստային հիմք

- Ստուգել մաքուր build/ctest baseline-ը։
- Առանձնացնել `tests/codegen_scalar_test.cxx`-ի ընդհանուր harness-ը նոր
  `tests/test_codegen.hxx` ֆայլում՝ `Compiled`, `compile`, `compileSource`,
  `mainFunction`, `storesIn`, `loadsIn`, `allocasIn` և `lastStoredValue`։
- Թարմացնել `codegen_scalar_test.cxx`-ը, որ օգտագործի այդ header-ը։
- Ստեղծել `tests/codegen_controlflow_test.cxx` structural թեստերի համար և
  `tests/codegen_execution_test.cxx`՝ JIT-ով իրական արժեքների ստուգման համար։

###### Քայլ 1. Փոքր helper-ներ

`src/ircodegen.hxx`/`src/ircodegen.cxx`-ում ավելացնել նվազագույն helper-ներ.

- `createBlock(name)` — `BasicBlock::Create(_context, name, _frame->function)`։
- `emitCondition(Expression&)` — վերադարձնում է `i1` արժեքը՝ BOOL-ի
  ստուգմամբ։
- `emitReal(Expression&)` — վերադարձնում է `double` արժեքը՝ REAL-ի
  ստուգմամբ։
- `branchIfOpen(target)` — եթե ընթացիկ block-ը terminator չունի, ավելացնում է
  `br target`։
- `markUnreachableIfDead(block)` — եթե block-ը predecessor չունի, ավելացնում
  է `unreachable`։

Կոմենտարները՝ հայերեն, առավելագույնը երեք տող։

###### Քայլ 2. `IF` / `ELSEIF` / `ELSE`

Փոխարինել `emit(If&)`-ի `unsupportedNode`-ը հետևյալ CFG-ով.

```text
նախնական block
      |
      v
  cond 1 --false--> cond 2 --false--> ... --false--> else կամ merge
      |                 |
    true              true
      v                 v
   then 1            then 2
      |                 |
      +--------+--------+
               v
             merge
```

Ալգորիթմ.

```cpp
merge = createBlock("if.merge");
cond = createBlock("if.cond");
branchIfOpen(cond);

for (i, branch) {
    setInsertPoint(cond);
    value = emitCondition(*branch._condition);

    then = createBlock("if.then");
    falseTarget =
        (i + 1 < branches.size()) ? createBlock("if.cond")
        : alternative             ? createBlock("if.else")
                                  : merge;

    CreateCondBr(value, then, falseTarget);

    setInsertPoint(then);
    emit(*branch._body);
    branchIfOpen(merge);

    cond = falseTarget;
}

if (alternative) {
    setInsertPoint(elseBlock);
    emit(*alternative);
    branchIfOpen(merge);
}

setInsertPoint(merge);
markUnreachableIfDead(merge);
```

Առանձնահատկություններ.

- Ամեն `ELSEIF` ստանում է իր condition և then block-ը. false ճյուղը գնում է
  հաջորդ condition block։
- `ELSE`-ի բացակայության դեպքում վերջին condition-ի false ճյուղը գնում է
  ուղիղ `merge`։
- Դատարկ `then`/`else`-ը branch է անում `merge`։
- `RETURN` պարունակող ճյուղը branch է անում `cleanup`, ոչ `merge`։
- Եթե բոլոր ճյուղերն ու `ELSE`-ն վերադարձնում են, `merge`-ը ստանում է
  `unreachable`, և հետագա հրամանները չեն գեներացվում։

###### Քայլ 3. `WHILE`

```cpp
cond = createBlock("while.cond");
body = createBlock("while.body");
exit = createBlock("while.exit");

branchIfOpen(cond);

setInsertPoint(cond);
value = emitCondition(*loop._condition);
CreateCondBr(value, body, exit);

setInsertPoint(body);
emit(*loop._body);
branchIfOpen(cond);

setInsertPoint(exit);
```

Այս ձևով.

- condition-ը գտնվում է loop header-ում և վերընթերցվում/վերընթահաշվարկվում է
  ամեն իտերացիայում,
- body-ի վերջը branch է անում cond,
- `RETURN`-ը body-ից գնում է cleanup՝ շրջանցելով cond,
- nested loop-երը ստանում են իրենց block-երը,
- loop-ից հետո շարունակվում է exit block-ում։

###### Քայլ 4. `FOR`

```cpp
preheader = _builder.GetInsertBlock();

begin = emitReal(*loop._begin);
end   = emitReal(*loop._end);
step  = ConstantFP::get(doubleTy, loop._step->_value);

store begin -> counter.slot;

cond = createBlock("for.cond");
body = createBlock("for.body");
inc  = createBlock("for.inc");
exit = createBlock("for.exit");

branchIfOpen(cond);

setInsertPoint(cond);
current = load counter.slot;
predicate = step > 0
    ? CreateFCmpOLE(current, end)
    : CreateFCmpOGE(current, end);
CreateCondBr(predicate, body, exit);

setInsertPoint(body);
emit(*loop._body);
branchIfOpen(inc);

setInsertPoint(inc);
current = load counter.slot;
next = CreateFAdd(current, step);
store next -> counter.slot;
branchIfOpen(cond);

setInsertPoint(exit);
```

Պահանջվող ստուգումներ.

- counter-ի storage-ը գոյություն ունի և REAL է,
- `begin`/`end`-ը REAL են,
- `step`-ը զրո չէ (semantic-ն արդեն երաշխավորում է, codegen-ը՝ որպես
  internal assumption)։

Վարքը.

- Դրական step՝ `<=`, բացասական step՝ `>=`։
- `begin`-ը store է արվում մեկ անգամ, `end`-ը՝ SSA արժեք preheader-ից։
- Մարմնում counter-ի փոփոխությունը տեսանելի է հաջորդ condition-ին և
  increment-ին, որովհետև ամեն անգամ load է արվում slot-ից։
- Ցիկլից հետո counter-ը պահում է վերջին `false` condition-ի արժեքը. զրո
  իտերացիայի դեպքում՝ `begin`-ը։
- Early return-ը branch է անում cleanup՝ բաց թողնելով increment-ը։

###### Քայլ 5. `RETURN` և cleanup

`emit(Return&)`-ը պահել անփոփոխ, բայց ամրապնդել թեստերով.

- ցանկացած խորության `RETURN` branch է անում նույն `cleanup` block,
- cleanup-ում լինում է ուղիղ մեկ `ret`,
- return slot-ը store է արվում մինչև cleanup branch-ը,
- cleanup-ը load է անում return slot-ը,
- loop-ի early return-ը չի անցնում increment-ով,
- nested IF/loop-ից return-ը չի ստեղծում լրացուցիչ `ret`։

###### Քայլ 6. Թեստեր

**Structural թեստեր — `[codegen-controlflow]`**

Ստուգել CFG-ը, terminator-ները, block-երի քանակը և հարաբերությունները, ոչ
մեծ IR snapshot-ներ։

`IF`:

- պարզ IF առանց ELSE-ի,
- բազմաճյուղ IF/ELSEIF/ELSE,
- nested IF,
- դատարկ then/else,
- RETURN պարունակող ճյուղ,
- բոլոր ճյուղերով վերադարձ և դրանից հետո անհասանելի հրաման,
- short-circuit condition IF-ում։

`WHILE`:

- condition/body/exit և body→condition backedge,
- condition-ի վերընթերցում,
- nested WHILE,
- early return body-ից,
- դատարկ body,
- WHILE-ից հետո հրամանը exit block-ում,
- loop body-ում `DIM`-ի կրկնակի reset։

`FOR`:

- cond/body/inc/exit block-երը,
- դրական step → `FCMP_OLE`, բացասական → `FCMP_OGE`,
- default `1.0`, `+N`, `-N` step-եր,
- `begin`/`end`-ի մեկանգամյա հաշվարկ. `end`-ի load-ը preheader-ում է,
  condition-ում՝ ոչ,
- counter-ի փոփոխում body-ում,
- զրո իտերացիա և վերջնական counter,
- nested FOR,
- early return՝ առանց increment-ի։

`RETURN`/cleanup:

- մեկ cleanup և մեկ `ret`,
- բոլոր return-ները branch են նույն cleanup,
- return slot-ի store/load կապը,
- nested return-ներ։

**Execution թեստեր — `[codegen-execution]`**

Քանի որ `Main`-ը procedure է, իսկ user call-երը դեռ չեն աջակցվում, արժեքները
ստուգելու համար օգտագործել LLVM MCJIT-ը թեստերում և ուղղակի կանչել
գեներացված scalar ֆունկցիաները։ Ավելացնել `ExecutionEngine`/`MCJIT`
բաղադրիչները թեստային target-ին և կանչել ֆունկցիան `getPointerToFunction(Function*)`-ով՝
internal linkage-ի հետ խնդիր չունենալու համար։

Օրինակ ծրագրեր.

- `Choose(x)`: IF/ELSEIF/ELSE, բոլոր ճյուղերում `RETURN` → ստուգել 1/2/3
  արժեքները։
- `SumTo(n)`: WHILE-ով գումար → `SumTo(5) == 15`։
- `LastUp()`: `FOR i = 1 TO 5` → վերադարձնել `i`, սպասել `6`։
- `LastDown()`: `FOR i = 5 TO 1 STEP -1` → սպասել `0`։
- `ZeroIterations()`: `FOR i = 5 TO 1` → սպասել `5`։
- `EndOnce()`: body-ում փոխել `end`-ի variable-ը → ցիկլը պետք է օգտագործի
  սկզբնական արժեքը։
- `MutatingCounter()`: body-ում փոխել counter-ը → ստուգել վերջնական արժեքը։
- `Find()`: FOR/WHILE-ի ներսում early `RETURN` → ստուգել վերադարձված արժեքը և
  որ ցիկլը չի շարունակվում։
- `Nested()`: nested FOR/WHILE → ստուգել գումարը։

Եթե MCJIT-ը որևէ պատճառով անկայուն լինի, պարտադիր baseline-ը մնում է
structural թեստերը + `lli` smoke-ը, իսկ JIT-ը՝ որպես առանձին նշված
բացթողում։

**`lli` smoke**

Ավելացնել `tests/controlflow_smoke.bas`՝ IF/ELSEIF/ELSE, WHILE, դրական և
բացասական FOR, nested loop և counter mutation պարունակող ծրագիր։ Գրանցել
`prunus.lli.controlflow` CTest և վերօգտագործել `tests/lli_smoke.cmake`-ը։

##### Փոփոխվող ֆայլերը

| Ֆայլ | Փոփոխություն |
|---|---|
| `src/ircodegen.cxx` | `emit(If&)`, `emit(While&)`, `emit(For&)`, helper-ներ |
| `src/ircodegen.hxx` | helper-ների հայտարարություններ, անհրաժեշտության դեպքում |
| `tests/test_codegen.hxx` | ընդհանուր CodeGen թեստային harness |
| `tests/codegen_scalar_test.cxx` | անցում ընդհանուր harness-ին |
| `tests/codegen_controlflow_test.cxx` | նոր structural թեստեր |
| `tests/codegen_execution_test.cxx` | նոր MCJIT execution թեստեր |
| `tests/controlflow_smoke.bas` | նոր `lli` smoke ծրագիր |
| `tests/CMakeLists.txt` | նոր թեստեր, `prunus.lli.controlflow`, `ExecutionEngine`/`MCJIT` |
| `specs/10-ircodegen-spec.md` | IF/WHILE/FOR կարգավիճակներ, test matrix, current state |
| `specs/README.md` | CodeGen-ի ընթացիկ վիճակ |
| `work-plan.md` | ընթացիկ վիճակ |
| `ir-codegen-plan.md` | Փուլ 4-ի ավարտի նշում |
| `AGENTS.md` | «codegen skeleton» նկարագրության թարմացում |

##### Ընդունման չափանիշ

- Scalar `IF`/`ELSEIF`/`ELSE`, `WHILE`, `FOR` ծրագրերը գեներացնում են վավեր
  IR և անցնում `verifyModule`-ով։
- Բոլոր structural թեստերը անցնում են։
- MCJIT execution թեստերը ստուգում են ճյուղերի, ցիկլերի, counter-ի և early
  return-ի իրական արժեքները։
- `prunus.lli.controlflow`-ը անցնում է։
- `RETURN`-ը ցանկացած խորությունից գնում է միակ cleanup, և cleanup-ում լինում
  է միայն մեկ `ret`։
- Ամբողջ `ctest`-ը, `clang-format --dry-run --Werror`-ը և մաքուր build-ը
  անցնում են։

Ստուգման հրամաններ.

```sh
cmake -S . -B build
cmake --build build -j 8
ctest --test-dir build --output-on-failure
./build/tests/prunus-tests "[codegen-controlflow]"
./build/tests/prunus-tests "[codegen-execution]"
clang-format --dry-run --Werror src/*.cxx src/*.hxx tests/*.cxx tests/*.hxx \
    runtime/src/*.c runtime/src/*.h runtime/include/*.h
```

##### Ռիսկեր և մեղմացում

1. **Անհասանելի merge block.** Լուծում՝ `hasNPredecessorsOrMore(1)` ստուգում
   և `unreachable` terminator. թեստ՝ all-return IF + հետագա հրաման։
2. **Short-circuit condition-ի insertion point.** Condition-ը կարող է ստեղծել
   լրացուցիչ block-եր. branch-ը պետք է արվի `emit`-ից հետո ընթացիկ block-ից։
   Թեստ՝ IF/WHILE `AND`/`OR` պայմանով։
3. **FOR-ի `end`-ի կրկնակի հաշվարկ.** `end`-ը պահել SSA արժեքով preheader-ում
   և չվերընթերցել condition-ում։ Թեստ՝ body-ում `end`-ի փոփոխմամբ։
4. **FOR-ի վերջնական counter.** Condition-ը և increment-ը պետք է load անեն
   slot-ից, ոչ պահված սկզբնական արժեքից։ Թեստ՝ counter mutation + JIT։
5. **MCJIT internal linkage.** Օգտագործել `getPointerToFunction(Function*)`, ոչ
   միայն անունով lookup։ Թեստային module-ը պահել կենդանի `LLVMContext`-ով։
6. **Անվերջ ցիկլ թեստում.** Բոլոր execution թեստերը՝ վերջավոր սահմաններով,
   CTest timeout-ով։
7. **Կրկնվող block-երի անուններ.** Թեստերը հիմնել successor/terminator
   կապերի վրա, ոչ միայն block-երի անունների։

### Փուլ 5․ user subroutine-ների կանչեր

_Կարգավիճակ (2026-12-04). Ֆունկցիոնալ մասը ավարտված է. `CALL`-ը և scalar
`Apply`-ը lowering-վում են, արգումենտների կարգը, 0–5 արգումենտը,
forward/recursive/mutual execution-ը և անվտանգ սխալի դեպքերը ծածկված են,
baseline-ը՝ `ctest` 9/9։ Քայլ 7-ի փաստաթղթային/սպեցիօ փակումը նույնպես
ավարտված է։_

> **Անվանման մասին.** `work-plan.md`-ում սա M3-ի «calls» մասն է, իսկ
> ընթացիկ փուլային բաժանման մեջ՝ «Փուլ 2. User subroutine-ներ»։ Նույն
> աշխատանքն է. տարբերվում է միայն համարակալումը։

#### Նպատակ և սահման

Իրականացնել user subroutine-ների `CALL` (procedure) և `Apply` (function)
lowering-ը՝ միայն **scalar** պարամետրերով և **scalar** վերադարձվող
արժեքներով։

Փուլում **ՊԱՐՏԱՎՈՐ Է** աշխատեն.

- `CALL`՝ procedure կանչ, առանց արդյունքի,
- `Apply`՝ user function կանչ `REAL` կամ `BOOL` արդյունքով,
- արգումենտների ձախից աջ հաշվարկ,
- scalar պարամետրերի փոխանցում արժեքով,
- scalar return value,
- forward, recursive և mutual կանչեր,
- բազմաթիվ արգումենտներ,
- կանչերի ներքին սխալների և բացակայող binding-ների անվտանգ `Error`։

Փուլում **ՉԵՆ** մտնում.

- `TEXT` կամ զանգված պարամետրեր և վերադարձվող արժեքներ,
- `TEXT` result pointer-ի ABI-ի ամբողջական օգտագործումը,
- builtin-ների (`Print`, `Input`, `NUM`, `STR`, `LEN`) lowering-ը,
- object file, runtime link, CLI և executable,
- parser-ի, semantic-ի կամ runtime-ի նոր լեզվական կանոններ,
- optimization pipeline, inline, tail-call կամ debug info։

`TEXT`/զանգված պարամետրերով կամ `TEXT` վերադարձով կանչը այս փուլում
**ՊԱՐՏԱՎՈՐ Է** վերադարձնի բացահայտ `Error`, ոչ crash և ոչ կիսատ IR։
Դա նույնպես պետք է ծածկվի բացասական թեստով, որպեսզի Phase 3-ին անցնելիս
հին «unsupported» ճյուղը չմնա աննկատ։

#### Արդեն առկա հիմքը

- `declareSubroutines()`-ը բոլոր user subroutine-ների համար ստեղծում է
  `avium.subroutine.<SymbolId>` անունով `InternalLinkage` `llvm::Function` և
  լրացնում `_functions` քարտեզը մինչև որևէ մարմնի գեներացումը։
- `createFunctionType()`-ը քարտեզագրում է `REAL → double`, `BOOL → i1`,
  `TEXT → ptr`, զանգված → `ptr`, procedure → `void`, իսկ `TEXT` ֆունկցիայի
  առաջին պարամետրը՝ caller-ի result storage։
- `SemanticModel`-ը `Call`/`Apply` հանգույցների համար արդեն պահում է
  callee-ի `SymbolId`-ը, իսկ `TypeCheckingPass`-ը ստուգում է կանչվողի տեսակը,
  արգումենտների քանակը, տիպերը և արգումենտների արտահայտությունների տիպերը։
- `FunctionFrame`-ը, entry/body/cleanup block-երը, scalar պարամետրերի slot-երը,
  `storeParameters()`, scalar return slot-ը և `emit(Return&)`-ը արդեն կան։
- Scalar արտահայտությունները, `IF`/`WHILE`/`FOR`-ը և short-circuit-ը
  արդեն աշխատում են, ուստի կանչերը պետք է աշխատեն այդ բոլոր համատեքստերում։
- `emit(Call&)`-ը և `emit(Apply&)`-ը ներկա պահին վերադարձնում են
  `unsupportedNode`։ `declareSubroutines()`-ը դեռևս ուղղակի dereference է
  անում `SemanticModel`-ի և `SymbolTable`-ի կապերը, իսկ `storeParameters()`-ը
  չի ստուգում արգումենտների քանակը/տիպերը։ Այս երկուսը նույնպես պետք է
  ամրապնդվեն «անվտանգ սխալ» պահանջի համար։

#### Դիզայնի որոշումներ

1. **Միայն `SymbolId`-ով lookup.** Callee-ն ընտրվում է
   `_model.symbol(node.id())`-ով, ապա `_symbols.subroutine(id)`-ով և
   `_functions[id]`-ով։ `Call::_callee`/`Apply::_callee` անունը օգտագործվում է
   միայն սխալի հաղորդագրության մեջ, ոչ որոնման համար։
2. **Մեկ ընդհանուր ենթակառուցվածք.** `CALL`-ը և `Apply`-ը պետք է
   օգտագործեն նույն callee-resolver-ը և արգումենտների emitter-ը, որպեսզի
   տիպերի, քանակի և սխալների կանոնները չկրկնվեն։
3. **Ձախից աջ գնահատում.** Արգումենտները գնահատվում են հաջորդական
   ցիկլով՝ յուրաքանչյուրի արժեքը պահելով `std::vector<llvm::Value*>`-ում։
   `CreateCall`-ին չպետք է փոխանցել braced-init-list, որովհետև C++-ը
   չի երաշխավորում արգումենտների գնահատման կարգը։ Արտահայտությունների
   ամեն քայլից հետո insertion point-ը պետք է վերցվի ընթացիկ block-ից, ոչ
   նախապես պահվածից. short-circuit-ը կարող է ստեղծել նոր block։
4. **Scalar-only պահապան.** Resolver-ը մինչև արգումենտների գնահատումը
   մերժում է builtin-ը, `TEXT`/զանգված պարամետրը, `TEXT` վերադարձը և
   անհայտ/անվավեր callee-ն։ Դա կանխում է, որ caller-ը կիսատ Text/array ABI
   գեներացնի։
5. **`CALL`-ը՝ procedure, `Apply`-ը՝ function.** `CALL`-ը պահանջում է
   `signature.returnType == nullptr`, `Apply`-ը՝ ոչ `nullptr`։ Հակառակ
   դեպքը semantic-ը մերժում է, բայց codegen-ը պահպանում է պաշտպանիչ
   `Error`-ը։ `CALL`-ի վերադարձած `void` արժեքը երբեք չի օգտագործվում։
6. **Արդյունքը՝ անմիջական։** `REAL`/`BOOL` `Apply`-ը վերադարձնում է
   `RValue::scalar(callInst, resultType)`, որտեղ `resultType`-ը վերցված է
   `_model.type(node.id())`-ից և համեմատվում է signature-ի հետ։ `TEXT`
   արդյունքը այս փուլում բացահայտ `Error` է։
7. **Արժեքով փոխանցում.** Scalar պարամետրերը callee-ի entry-ում պահվում են
   իր slot-ում։ Caller-ի փոփոխականի slot-ը չի փոխանցվում. caller-ի
   արտահայտությունը load է արվում մինչև call-ը, ուստի callee-ը չի կարող
   փոխել caller-ի scalar-ը։
8. **Forward/recursion-ը՝ առանց հատուկ ճյուղի.** Բոլոր ֆունկցիաները
   նախապես հայտարարված են, իսկ recursive կանչը պարզապես `CallInst` է դեպի
   նույն `llvm::Function`-ը։ Compiler-ը չի inline անում և չի մտնում նոր
   `emit(Subroutine&)`-ի մեջ, ուստի compile-time recursion չկա։
9. **Անվտանգ սխալ.** Բացակայող/անվավեր `SymbolId`-ը, ոչ-subroutine
   symbol-ը, `_functions`-ում բացակայող function-ը, builtin-ը և
   `TEXT`/զանգված դեպքը վերադարձնում են `Error{line, message}`։ Չի
   օգտագործվում `report_fatal_error()` կամ `abort()`։
10. **`CALL`-ի շարահյուսությունը չի փոխվում.** Օգտագործվում է
    `CALL f a, b` ձևը՝ ըստ `specs/99-syntax.md`-ի։ `CALL f(a, b)`-ն
    ներկա parser-ով փակագծերի/խմբավորման հարց է և այս փուլի պահանջ չէ. թեստերը
    գրվում են կանոնական ձևով։
11. **Semantic-ի չկրկնում.** Կանչի `CALL`/`Apply` role-ը, արգումենտների
    քանակը/տիպը և result type-ի համապատասխանությունը արդեն ստուգել է
    semantic-ը։ Codegen-ը դրանք նորից չի վավերացնում որպես լեզվական
    կանոն. պահում է միայն phase-ի պաշտպանիչները (`TEXT`, զանգված, builtin),
    անվավեր/բացակայող `SymbolId`-ի անվտանգ մերժումը, արգումենտների քանակի
    պաշտպանիչը և LLVM-ի վերջնական type/verifier ստուգումը։ Սա համապատասխանում
    է `specs/10-ircodegen-spec.md`-ի «codegen-ը չի կրկնում semantic-ը»
    պայմանագրին։

#### Իրականացման քայլերը

##### Քայլ 0. Baseline, թեստային harness և ծրագրի քարտեզ

_Կարգավիճակ (2026-12-04). Բազային build/ctest-ը կանաչ է (8/8),
`tests/codegen_calls_test.cxx`-ը գրանցված է, `test_codegen.hxx`-ում ավելացված են
ենթածրագրի, `CallInst`-երի և AST `Call`/`Apply` հանգույցների helper-ները,
`Jit`-ը՝ 0–5 `double` արգումենտի և `BOOL`-ի համար։ `tests/calls_smoke.bas`-ը
ավելացված է. `prunus.lli.calls` CTest-ը գրանցվեց Քայլ 3-ում և անցնում է։_

Տևողությունը՝ ~0.5 օր։

- Ստուգել մաքուր `cmake --build build` և `ctest --test-dir build --output-on-failure`
  baseline-ը (ներկա վիճակում՝ 9/9)։
- Ստեղծել `tests/codegen_calls_test.cxx`՝ `[codegen-calls]` tag-ով և
  գրանցել `tests/CMakeLists.txt`-ում։
- `tests/test_codegen.hxx`-ում ավելացնել փոքր helper-ներ.
  - `subroutineFunction(compiled, name)`՝ `SymbolId`-ով `llvm::Function` գտնելու,
  - `callInstructionsIn(block)`՝ block-ի `CallInst`-երը հերթականությամբ,
  - `firstCallTo(function)` / `findCall(compiled)` և `findApply(compiled)`՝
    բացասական թեստերի համար AST հանգույցը գտնելու,
  - `callsInOrder(block, {names...})`՝ ձախից աջ կարգը ստուգելու։
- `codegen_execution_test.cxx`-ի `Jit` helper-ը ընդլայնել.
  - 0–5 `double` արգումենտով `callReal`,
  - `BOOL` վերադարձի և `BOOL` արգումենտի համար `callBool` կամ առանձին
    typed helper,
  - արգումենտների քանակին համապատասխանող ճշգրիտ function-pointer cast,
    ոչ ավելի լայն signature-ով UB։
- Ստեղծել `tests/calls_smoke.bas`՝ forward, recursive, mutual, բազմաարգումենտ
  և `CALL` պարունակող ծրագիր։ Այն կգործարկվի `lli`-ով `prunus.lli.calls`
  CTest-ով (`lli_smoke.cmake`-ի վերօգտագործմամբ)։

##### Քայլ 1. Ընդհանուր callee-resolver և արգումենտների emitter

_Կարգավիճակ (2026-12-04). Իրականացված են `Callee`, `resolveCallee`,
`emitArguments`, `validSymbolId` և `declareSubroutines`/`storeParameters`
hardening-ը։ `CALL`/`Apply`-ը դեռ միացված չեն, ուստի resolver-ը կսպառվի
Քայլ 2–3-ում։ Բացասական թեստերը ծածկում են subroutine-ի և պարամետրի
բացակայող binding-ը ու անվավեր `SymbolId`-ն։ Resolver-ը չի կրկնում
semantic-ի role/type ստուգումները, այլ պահում է միայն phase-ի և ներքին
անվտանգության պաշտպանիչները։_

Տևողությունը՝ ~1 օր։

`src/ircodegen.hxx`-ում ավելացնել ներքին տիպեր/հայտարարություններ.

```text
struct Callee {
    llvm::Function* function;
    const SubroutineSymbol* symbol;
};

std::expected<Callee, Error> resolveCallee(
    const Node& node, std::string_view name);

std::expected<std::vector<llvm::Value*>, Error> emitArguments(
    const Node& node,
    const std::vector<Expression::Ptr>& arguments,
    const SubroutineSymbol& symbol);
```

`resolveCallee`-ի պահվող ստուգումները.

1. `_model.symbol(node.id())`-ը գոյություն ունի և `UnknownSymbol` չէ,
   հակառակ դեպքում՝ `"missing callee binding for '<name>'"`։
2. `_symbols.subroutine(id)`-ը `nullptr` չէ, հակառակ դեպքում՝
   `"callee '<name>' is not a subroutine"`։
3. `symbol->builtin == false`, հակառակ դեպքում՝
   `"built-in subroutine calls are not implemented yet"`։
4. `_functions.find(id)`-ը գտնվել է, հակառակ դեպքում՝
   `"callee '<name>' was not declared as a function"`։
5. `returnType == nullptr` կամ `returnType->_name != Text`։
6. Բոլոր պարամետրերը ոչ `nullptr` են, ոչ զանգված և ոչ `TEXT`։

`CALL`/`Apply` role-ը, `returnType`-ի համապատասխանությունը և արգումենտների
տիպերը **ՉԵՆ** կրկնվում. դրանք semantic-ի վավերականության մաս են։

Ներդնել նաև փոքր `validSymbolId(SymbolId)` helper (`id != UnknownSymbol &&
id <= _symbols.size()`) և օգտագործել այն `resolveCallee`-ում,
`declareSubroutines`-ում, `declareStorage`-ում և `storeParameters`-ում մինչև
`_symbols.*` կանչելը։ `SymbolTable::symbolValue`-ն անվավեր ID-ի համար
`std::out_of_range` է նետում, ուստի առանց այս ստուգման «բացակայող binding»-ը
կդառնա uncaught exception, ոչ `Error`։ Սա ուղղակիորեն պատասխանում է
«անվտանգ սխալ» պահանջին։

`emitArguments`-ի ալգորիթմը.

```cpp
if (arguments.size() != symbol.signature.parameters.size())
    return Error{node.line, "argument count does not match the subroutine signature"};

std::vector<llvm::Value*> values;
values.reserve(arguments.size());
for (const auto& argument : arguments) {
    auto value = emit(*argument);
    if (!value)
        return std::unexpected(std::move(value.error()));
    values.push_back(value->value);
}
return values;
```

Քանակի պաշտպանիչը մնում է միայն որպես ներքին `Error`՝ `CreateCall`-ի
assert-ից խուսափելու համար։ Արգումենտների տիպերը semantic-ն արդեն
հաստատել է, ուստի codegen-ը լրացուցիչ լեզվական type check չի անում։

Կարևոր է, որ `emit(*arguments[i])`-ը կանչվի ցիկլի մեջ՝ նախորդ արգումենտի
արդյունքը հաշվարկելուց հետո, ոչ `CreateCall`-ի արգումենտների ցանկում։
Եթե արգումենտներից մեկը short-circuit կամ `IF` է պարունակում, insertion
point-ը կարող է փոխվել. հաջորդ արտահայտությունը գեներացվում է ընթացիկ
block-ում, իսկ վերջնական call-ը՝ վերջին արտահայտության ավարտի block-ում։

Նույն քայլում ամրապնդել `storeParameters()`-ը.

- ստուգել `function->arg_size() == subroutine._parameters.size()`՝
  `getArg(i)`-ի assert-ից խուսափելու համար,
- պահել բացակայող/անվավեր պարամետրի `SymbolId`-ի անվտանգ `Error`-ը,
- տիպերի համեմատությունը **ՉԵՆ** կրկնվում. semantic-ն արդեն հաստատել է
  պարամետրերի համապատասխանությունը,
- `TEXT` return-ով ֆունկցիայի դեպքը մինչ այդ արդեն մերժվում է
  `emit(Subroutine&)`-ում, ուստի լրացուցիչ result-ptr արգումենտի հետ
  շփոթություն չի առաջանում։

Նաև `declareSubroutines()`-ը դարձնել `std::expected<void, Error>`.

- `_model.symbol(subroutine->id())`-ի բացակայությունը կամ `UnknownSymbol`-ը՝
  `Error`,
- `_symbols.subroutine(id) == nullptr`-ը՝ `Error`,
- `subroutineSymbol.id`-ով duplicate `_functions.emplace`-ը՝ `Error`,
- `generate()`-ում արդյունքը propagate անել մինչև `emitSubroutines()`։

##### Քայլ 2. `CALL`՝ procedure կանչ

_Կարգավիճակ (2026-12-04). `emit(Call&)`-ը միացված է resolver-ին և
`emitArguments`-ին. procedure call-ը գեներացվում է առանց արդյունքի, իսկ
ձախից աջ և nested control-flow թեստերը անցնում են։ `Apply`-ը դեռ
`unsupportedNode` է։_

Տևողությունը՝ ~1 օր։

`emit(Call&)`-ը.

```cpp
auto callee = resolveCallee(node, node._callee);
if (!callee)
    return std::unexpected(std::move(callee.error()));

auto arguments = emitArguments(node, node._arguments, *callee->symbol);
if (!arguments)
    return std::unexpected(std::move(arguments.error()));

_builder.CreateCall(callee->function, *arguments);
return {};
```

Պահանջներ.

- `CALL`-ը արդյունք չի վերադարձնում և չի օգտագործում `CallInst`-ի
  return արժեքը։
- Դատարկ արգումենտների ցանկը վավեր է (`CALL One`)։
- Բազմաթիվ արգումենտները փոխանցվում են ըստ signature-ի հերթականության։
- `CALL`-ը կարող է լինել `IF`-ի, `WHILE`-ի և `FOR`-ի մարմնում, ինչպես նաև
  այդ կառուցվածքների ներսում գտնվող հաջորդական հրամանների մեջ։
- `CALL`-ից հետո insertion point-ը մնում է նույն block-ում. հաջորդ հրամանը
  գեներացվում է սովորական կարգով։
- Procedure-ի `RETURN` չկա semantic-ի շնորհիվ. codegen-ը չի ավելացնում
  արհեստական return արժեք։

Թեստեր.

- կանչը թիրախավորում է ճիշտ `avium.subroutine.<id>`-ն,
- `CallInst`-ը `void` է, արգումենտների քանակը և տիպերը ճիշտ են,
- դատարկ, մեկ, երեք և հինգ արգումենտ,
- `CALL` nested `IF`/`WHILE`/`FOR`-ում,
- `CALL`՝ որպես մեկ այլ կանչի արգումենտ չի թույլատրվում լեզվով
  (`CALL`-ը statement է, ոչ expression), ուստի այդպիսի թեստ չի գրվում։

##### Քայլ 3. `Apply`՝ scalar user function կանչ

_Կարգավիճակ (2026-12-04). `emit(Apply&)`-ը միացված է resolver-ին և
`emitArguments`-ին, վերադարձնում է `REAL`/`BOOL` արժեք անմիջական
`CallInst`-ով։ Nested կանչերի ձախից աջ կարգը, `BOOL`-ը պայմանում և
`Add(Mul(2,3),4)`-ը ծածկված են execution թեստերով։ `prunus.lli.calls`-ը
գրանցված է և անցնում է։_

Տևողությունը՝ ~1 օր։

`emit(Apply&)`-ը.

```cpp
auto callee = resolveCallee(node, node._callee);
if (!callee)
    return std::unexpected(std::move(callee.error()));

const auto* resultType = _model.type(node.id());
if (resultType == nullptr)
    return Error{node.line, "missing result type for a function call"};
if (resultType->isArray())
    return Error{node.line, "array-returning calls are not supported"};
if (resultType->base()._name == ScalarType::Name::Text)
    return Error{node.line, "TEXT-returning calls are not supported in this phase"};

auto arguments = emitArguments(node, node._arguments, *callee->symbol);
if (!arguments)
    return std::unexpected(std::move(arguments.error()));

auto* call = _builder.CreateCall(callee->function, *arguments);
if (call->getType() != fromCerasusType(resultType->base()))
    return Error{node.line, "function call produced an unexpected LLVM type"};

return RValue::scalar(call, resultType);
```

`resultType`-ի համապատասխանությունը signature-ին semantic-ն արդեն ստուգել է։
Codegen-ում մնում է միայն LLVM-ի վերջնական `call->getType()` պաշտպանիչը՝
որպես ներքին սխալի բացահայտում, ոչ լեզվական type checking։

Պահանջներ.

- `REAL` ֆունկցիան վերադարձնում է `double`, `BOOL`-ը՝ `i1`։
- Արդյունքը կարող է օգտագործվել `LET`-ի աջ կողմում, `RETURN`-ում, `IF`/
  `WHILE` պայմանում, թվաբանական/համեմատական արտահայտությունում և որպես
  մեկ այլ կանչի արգումենտ։
- Nested `Apply`-ը գնահատվում է ձախից աջ. օրինակ
  `Add(Mul(2, 3), 4)`-ում նախ `Mul`, ապա `Add`։
- `TEXT` արդյունքը, զանգվածը և procedure-ն որպես expression՝ բացահայտ
  `Error`։
- Արդյունքի տիպը վերցվում է `SemanticModel`-ից, ոչ AST-ից նորից
  հաշվարկվում. codegen-ը չի կրկնում type checking-ը։

Թեստեր.

- `REAL` և `BOOL` վերադարձ,
- դատարկ արգումենտներ (`Zero()`),
- մեկ և բազմաթիվ արգումենտներ,
- nested `Apply` և արդյունքի օգտագործում մեծ արտահայտության մեջ,
- `RETURN F(x)`՝ early return-ի և cleanup-ի հետ,
- `IF F(x) THEN` և `WHILE F(x)` պայմաններ,
- `LET y = F(x) + G(z)`։
- Scalar-ի արժեքով փոխանցումը՝ `Bump(x)`-ը փոխում է իր լոկալ `x`-ը, բայց
  caller-ի `x`-ը մնում է նույնը. JIT օրինակ՝ `RETURN x * 100 + Bump(x)`
  `x = 5`-ի դեպքում պետք է տա `506`, ոչ `606`։

##### Քայլ 4. Ձախից աջ կարգ և բազմաթիվ արգումենտներ

_Կարգավիճակ (2026-12-04). `First`/`Second`/`Third`/`Combine` structural
թեստը հաստատում է ձախից աջ կարգը, `CALL`/`Apply`-ը ծածկված են 5
արգումենտով, `AND`/`OR` աջ օպերանդի `Apply`-ը մնում է guarded block-ում։
Execution թեստերը ստուգում են 5 արգումենտ, 0 արգումենտ և scalar-ի
արժեքով փոխանցումը (`Bump`/`Caller`՝ 506)։_

Տևողությունը՝ ~0.5 օր։

- Structural թեստ՝ `LET result = Combine(First(1), Second(2), Third(3))`։
  Ստուգել, որ IR-ում `First`-ի call-ը նախորդում է `Second`-ին, `Second`-ը՝
  `Third`-ին, և միայն հետո է `Combine`-ը. ստուգումը՝ block-ի `CallInst`
  հերթականությամբ, ոչ մեծ snapshot-ով։
- Նույնը՝ `CALL Procedure First(1), Second(2)` ձևով. argument call-երը
  պետք է լինեն ձախից աջ, ապա procedure call-ը։
- 3, 4 և 5 արգումենտով ֆունկցիաների համար JIT թեստեր՝ ճշգրիտ
  function-pointer cast-ով։
- Short-circuit-ի հետ փոխազդեցություն՝ `IF flag AND F() THEN ...`-ում
  `F`-ի call-ը պետք է լինի աջ օպերանդի block-ում և կատարվի միայն
  `flag == TRUE` դեպքում։ Ստուգել CFG-ը (false edge-ը՝ ուղիղ merge,
  աջ օպերանդի block-ը՝ միայն ձախը true լինելու դեպքում), ոչ IR-ից
  call-ի բացակայությունը. codegen-ը աջ block-ը գեներացնում է նաև
  constant false-ի դեպքում։ Նույն ձևով՝ `flag OR F()`։
- Արգումենտը կարող է լինել `AND`/`OR` արտահայտություն, որը ներսում
  block է ստեղծում. համոզվել, որ վերջնական `CreateCall`-ը տեղադրվում է
  ճիշտ merge block-ում։

##### Քայլ 5. Forward, recursive և mutual calls

_Կարգավիճակ (2026-12-04). Structural թեստերը հաստատում են forward,
recursive և mutual call-երի ճիշտ թիրախները։ JIT-ով ստուգված են
`Fact(5) = 120`, `Fib(10) = 55`, `Power(2,10) = 1024`,
`Gcd(18,192) = 6`, `IsEven`/`IsOdd` mutual recursion-ը,
`Forward() = 42` և փոխկապակցված `Interconnected() = 122`։_

Տևողությունը՝ ~1–1.5 օր։

Այս քայլում նոր lowering չի ավելանում. միայն ապացուցվում է, որ նախնական
հայտարարումը և `_functions` քարտեզը բավարար են։

Թեստային ծրագրեր.

- **Forward:** `Main`-ը կանչում է `Helper`-ին, որը սահմանված է `Main`-ից հետո։
- **Recursive:** `Fact(n)`, `Fib(n)` կամ `SumTo(n)`՝ բազային դեպքով և
  սահմանափակ մուտքով։
- **Mutual:** `IsEven(n)` ↔ `IsOdd(n)`՝ փոխադարձ կանչերով։
- **Recursive with multiple args:** `Power(base, exponent)` կամ
  `Gcd(x, y)`-ի recursive տարբերակ։
- **Interconnected:** `Main`/`Run`-ը կանչում է մի քանի ֆունկցիա, որոնք
  իրար են կանչում. օրինակ `Sum3(Gcd(18, 192), Fact(5), 1)`։

Ստուգումներ.

- ամեն կանչ թիրախավորում է ճիշտ `avium.subroutine.<SymbolId>`-ն,
- recursive call-ը չի առաջացնում compile-time անվերջ ռեկուրսիա,
- mutual call-երի երկու ուղղություններն էլ գեներացված են,
- JIT արդյունքները ճիշտ են (`Fact(5) == 120`, `Gcd(18, 192) == 6`,
  `IsEven(10) == TRUE`, `IsOdd(10) == FALSE` և այլն),
- module-ը անցնում է `verifyModule`-ով,
- `lli` smoke-ը (`prunus.lli.calls`) ավարտվում է առանց սխալի։

##### Քայլ 6. Կանչերի սխալներ և բացակայող binding-ներ

_Կարգավիճակ (2026-12-04). Ավելացված են բացասական թեստեր՝ `CALL`-ի և
`Apply`-ի բացակայող binding, ոչ-subroutine callee, անվավեր `SymbolId`,
builtin, `TEXT` վերադարձ և `TEXT` պարամետր։ Բոլորը վերադարձնում են
`Error`՝ առանց crash-ի. լեզվական role/type/arity դեպքերը մնում են
`semantic_test.cxx`-ում։_

Տևողությունը՝ ~1 օր։

Բացասական թեստերը գրվում են `[codegen-calls]` tag-ով և ստուգում են
`Error`-ի տողը/հաղորդագրությունը, ոչ crash-ը։ Քանի որ semantic-ը
նորմալ ծրագրում բացառում է այս դեպքերը, թեստերում `SemanticModel`-ը
միտումնավոր վերակապվում է (`bind`) բացակայող կամ անվավեր `SymbolId`-ի։

Պահվող (ոչ semantic-ի կրկնություն) դեպքեր.

1. `Call`/`Apply` հանգույցի binding-ը բացակայում է (`UnknownSymbol`)՝
   `"missing callee binding"`։
2. Binding-ը ցույց է տալիս ոչ-subroutine symbol-ի (օրինակ՝ փոփոխականի)՝
   `"not a subroutine"`։
3. Binding-ը ցույց է տալիս գոյություն չունեցող/սահմանազատված SymbolId-ի
   (`id > _symbols.size()`)՝ `Error`, ոչ `std::out_of_range` exception։
4. `_functions`-ում չգտնված callee (օրինակ՝ builtin կամ ծրագրից դուրս
   symbol)՝ `"was not declared as a function"` կամ builtin-ի հաղորդագրություն։
5. `TEXT` վերադարձնող user function-ի կանչ կամ `TEXT` պարամետրով
   subroutine-ի կանչ՝ բացահայտ phase `Error`։
6. Subroutine-ի binding-ի բացակայություն `declareSubroutines()`-ում՝
   `Error`, ոչ dereference/crash։
7. Ձախողումից հետո `_builder`-ի insertion point-ը մաքրվում է, և
   `generate()`-ը չի վերադարձնում կիսատ module։

Արգումենտների քանակի/տիպի, `CALL`/`Apply` դերերի և result type-ի
անհամապատասխանությունները **ՉԵՆ** դիտվում որպես codegen-ի պարտադիր
թեստեր. դրանք լեզվական սխալներ են և արդեն ծածկված են `semantic_test.cxx`-ում։
Codegen-ի թեստերը ստուգում են միայն ներքին պայմանագրի խախտման անվտանգ
արձագանքը։

##### Քայլ 7. Փաստաթղթեր, սպեցիֆիկացիաներ և վերջնական ստուգում

_Կարգավիճակ (2026-12-04). Թարմացված են `specs/10-ircodegen-spec.md`-ը,
`specs/README.md`-ը, `AGENTS.md`-ը և `book/ch07-llvm-ir.md`-ը։ Փուլի
ընդունման ստուգումները անցնում են՝ `ctest` 9/9, ներառյալ
`prunus.lli.calls`-ը և MCJIT call թեստերը։_

Տևողությունը՝ ~1 օր։

- `specs/10-ircodegen-spec.md`-ում թարմացնել.
  - կարգավիճակը՝ «մասնակի (scalar control flow + user calls)»,
  - աղյուսակ 8-ում `Call`/`Apply`-ի կարգավիճակը՝ «Իրականացված (scalar user)»,
  - բաժին 14-ում նշել scalar-only սահմանը,
  - 17.2-ի Calls տողը՝ իրականացված թեստերով,
  - 18-րդ բաժնի «Իրականացված»/«ՆԱԽԱՏԵՍՎԱԾ» ցանկերը,
  - 20-րդ բաժնում ավելացնել կանչերի scalar-փուլի որոշումը, եթե անհրաժեշտ է։
- `specs/README.md`-ում CodeGen-ի ընթացիկ վիճակը դարձնել
  «Մասնակի (scalar control flow + user calls)»։
- `work-plan.md`-ում փակել M3-ի կանչերի կետերը և թարմացնել «Հաջորդ քայլը»։
- `ir-codegen-plan.md`-ի «Ներկա վիճակը» և այս բաժնի կարգավիճակը՝
  փաստացի արդյունքով։
- `AGENTS.md`-ի «Codegen currently supports ...» նկարագրությանը ավելացնել
  user scalar calls, նշելով, որ text/array-ը դեռ բաց է։
- `book/ch07-llvm-ir.md`-ում ավելացնել «User subroutine-ների կանչերը»
  բաժինը՝ իրական IR հատվածներով.
  - `avium.subroutine.<id>` նախնական հայտարարումը,
  - `CALL`-ի void call-ը,
  - `Apply`-ի scalar արդյունքը,
  - recursive/mutual call-երի CFG-ը,
  - left-to-right արգումենտների հերթականությունը,
  - բացահայտ `Error`-ի սահմանը (Text/array/builtin)։
- Գործարկել.
  - `cmake --build build`,
  - `ctest --test-dir build --output-on-failure`,
  - `./build/tests/prunus-tests "[codegen-calls]"`,
  - `./build/tests/prunus-tests "[codegen-execution]"`,
  - `clang-format --dry-run --Werror src/*.cxx src/*.hxx tests/*.cxx tests/*.hxx runtime/src/*.c runtime/src/*.h runtime/include/*.h`։

#### Փոփոխվող ֆայլերը

| Ֆայլ | Փոփոխություն |
|---|---|
| `src/ircodegen.hxx` | `Callee`, resolver-ի և `emitArguments`-ի հայտարարություններ, `declareSubroutines`-ի `expected` վերադարձ |
| `src/ircodegen.cxx` | resolver, արգումենտների ձախից աջ emitter, `emit(Call&)`, `emit(Apply&)`, `storeParameters`/`declareSubroutines` hardening |
| `tests/test_codegen.hxx` | AST հանգույց գտնելու, call-երի հերթականությունը և function lookup-ը ստուգող helper-ներ |
| `tests/codegen_calls_test.cxx` | նոր structural և negative թեստեր |
| `tests/codegen_execution_test.cxx` | `Jit` helper-ի ընդլայնում, recursion/mutual/multi-arg execution թեստեր |
| `tests/ircodegen_test.cxx` | «unsupported Call» թեստի փոխարինում մեկ այլ դեռ unsupported հանգույցով (օրինակ՝ `TEXT` DIM) |
| `tests/calls_smoke.bas` | նոր `lli` smoke ծրագիր |
| `tests/CMakeLists.txt` | նոր test file և `prunus.lli.calls` CTest |
| `specs/10-ircodegen-spec.md` | կարգավիճակ, lowering աղյուսակ, test matrix, current state |
| `specs/README.md` | CodeGen-ի ընթացիկ վիճակ |
| `work-plan.md` | M3-ի կանչերի կետերի փակում և հաջորդ քայլ |
| `ir-codegen-plan.md` | այս պլանի կարգավիճակի թարմացում |
| `AGENTS.md` | codegen-ի հնարավորությունների նկարագրություն |
| `book/ch07-llvm-ir.md` | user call-երի բաժինը՝ իրական IR-ով |

`runtime/`, `src/parser.cxx`, `src/typechecking.cxx` և `src/symbols.*` այս
փուլում **ՉՊԵՏՔ Է** փոխվեն, բացառությամբ այն դեպքերի, երբ թեստը բացահայտի
իրական թերություն։ Կանչերի լեզվական վավերությունը մնում է semantic-ի
պատասխանատվությունը։

#### Թեստերի մատրից

| Մակարդակ | Ինչ է ստուգվում | Ֆայլ |
|---|---|---|
| Structural | callee-ի `SymbolId`-ով ընտրություն, function signature, `CALL`-ի void լինելը, արգումենտների քանակ/տիպ | `codegen_calls_test.cxx` |
| Structural | արգումենտների ձախից աջ հերթականությունը, nested call-երի block-երը | `codegen_calls_test.cxx` |
| Structural | forward/recursive/mutual call-երի թիրախները | `codegen_calls_test.cxx` |
| Execution | `REAL`/`BOOL` արդյունքներ, 0–5 արգումենտ, nested արտահայտություններ | `codegen_execution_test.cxx` |
| Execution | `Fact`, `Fib`/`SumTo`, `Gcd`, `IsEven`/`IsOdd`, `Sum3` | `codegen_execution_test.cxx` |
| Negative | missing binding, ոչ-subroutine, `_functions`-ում բացակայող, builtin, role, `TEXT`/զանգված, քանակ/տիպ, subroutine binding | `codegen_calls_test.cxx` |
| `lli` smoke | forward/recursive/mutual/`CALL` ծրագրի վավեր IR և կատարում | `prunus.lli.calls` |
| Regression | scalar/control-flow baseline-ը չի կոտրվում | գործող 8 թեստերը |

Մեծ IR snapshot-ներ **ՉՊԵՏՔ Է** օգտագործվեն. բավարար են `verifyModule`-ը,
`CallInst`-ի թիրախը/տիպը, block-երի հաջորդականությունը և JIT արժեքները։

#### Ընդունման չափանիշ

1. `CALL`-ը գեներացնում է procedure call՝ առանց արդյունքի, ճիշտ
   `avium.subroutine.<SymbolId>` թիրախով։
2. `Apply`-ը `REAL`/`BOOL` user function-ի համար վերադարձնում է ճիշտ scalar
   արժեք և կարող է օգտագործվել ցանկացած scalar արտահայտությունում։
3. Արգումենտները հաշվարկվում են ձախից աջ, և դա ստուգված է structural
   թեստով. բազմաթիվ արգումենտները՝ 0–5 և ավելի, աշխատում են։
4. Scalar պարամետրերը փոխանցվում են արժեքով. callee-ն չի փոխում caller-ի
   փոփոխականը։
5. Forward, recursive և mutual կանչերը գեներացնում և կատարում են ճիշտ
   արդյունք։
6. Բացակայող/անվավեր binding-ը, builtin-ը և `TEXT`/զանգված դեպքը
   վերադարձնում են `Error`՝ առանց crash-ի և առանց invalid module-ի։
   Դերերի, քանակի և տիպի լեզվական անհամապատասխանությունները semantic-ի
   պատասխանատվությունն են։
7. Առնվազն մեկ «փոխկապակցված scalar ենթածրագրեր» ծրագիր (օրինակ՝
   `Gcd`, `Fact`, `IsEven`/`IsOdd`, `Sum3`) գեներացվում է, անցնում
   `verifyModule`-ով և JIT-ով տալիս է ճիշտ արժեքներ։
8. `prunus.lli.calls`-ը անցնում է, գործող 9 թեստերը չեն կոտրվում,
   `clang-format --dry-run --Werror`-ը մաքուր է։
9. `specs/10-ircodegen-spec.md`, `specs/README.md`, `work-plan.md`,
   `ir-codegen-plan.md`, `AGENTS.md` և `book/ch07`-ը համապատասխանում են
   փաստացի վարքին։

#### Ռիսկեր և մեղմացում

1. **Արգումենտների պատահական վերադասավորում.** C++-ի braced-init-list-ը
   չի երաշխավորում ձախից աջ կարգը։ Լուծում՝ հաջորդական `for` ցիկլ և
   `values.push_back`։ Թեստ՝ `First`/`Second`/`Third` call-երի հերթականություն։
2. **Short-circuit-ի block-երը արգումենտում.** `emit`-ից հետո insertion
   point-ը կարող է տեղափոխվել։ Լուծում՝ ամեն արգումենտից հետո օգտագործել
   ընթացիկ block-ը, վերջնական call-ը դնել վերջին արտահայտության ավարտի
   block-ում։ Թեստ՝ `AND`/`OR` արգումենտ։
3. **Կիսատ `TEXT` ABI.** `TEXT` վերադարձի result pointer-ը և `TEXT`
   պարամետրի copy-ն պատկանում են Phase 3-ին։ Լուծում՝ resolver-ում վաղ
   մերժում և բացասական թեստ, ոչ «աշխատող» կիսատ IR։
4. **Builtin-ների հետ շփոթություն.** `Print`-ը և մյուսները նույն
   `SubroutineSymbol`-ն են, բայց `_functions`-ում չեն։ Լուծում՝
   `builtin` դրոշի առանձին ստուգում և հստակ հաղորդագրություն։
5. **Գոյություն ունեցող թեստի կոտրվելը.** `ircodegen_test.cxx`-ի
   «unsupported Call» թեստը այս փուլում կդադարի ճիշտ լինելուց։ Լուծում՝
   այն փոխարինել դեռ unsupported `TEXT`/զանգվածային հանգույցով կամ
   թարմացնել սպասված հաղորդագրությունը։
6. **JIT-ի սխալ signature.** 3+ արգումենտի դեպքում սխալ function-pointer
   cast-ը UB է։ Լուծում՝ առանձին `callReal`/`callBool` ըստ արգումենտների
   քանակի և տիպի, կամ `llvm::FunctionType`-ից կառուցված ճշգրիտ cast։
   `BOOL` վերադարձի/պարամետրի ABI-ն platform-կախված է, ուստի նախընտրելի է
   structural ստուգումը կամ `BOOL`-ը `REAL`-ի փոխարկող փոքր wrapper
   ֆունկցիան, ոչ չմշակված `bool` function-pointer cast։
7. **Անվերջ recursion թեստում.** Բոլոր recursive թեստերը՝ բազային դեպքով
   և փոքր մուտքով. CTest timeout՝ գործող պրակտիկայով։
8. **Անունով lookup-ի վերադարձ.** `Call::_callee`-ն միայն հաղորդագրության
   համար է. եթե կոդը սկսի անունով որոնել, կկոտրվի `SymbolId`-ի
   պայմանագիրը։ Code review-ում ստուգել, որ lookup-ը միայն
   `_model.symbol`/`_symbols.subroutine`/`_functions`-ով է։
9. **`CALL f(a, b)` շարահյուսական շփոթություն.** Թեստերը գրել
   `CALL f a, b` ձևով՝ ըստ `99-syntax.md`-ի. parser-ի փակագծային
   հարցը թողնել առանձին որոշման։
10. **`storeParameters`-ի result-ptr շփոթություն.** `TEXT` ֆունկցիան
    ունի լրացուցիչ առաջին `ptr` պարամետր, իսկ scalar ֆունկցիան՝ ոչ։
    Լուծում՝ `TEXT` return-ի վաղ մերժում և scalar ֆունկցիաների համար
    `arg_size == parameters.size()` ստուգում։

#### Ժամանակացույց (1–1.5 շաբաթ)

| Օր | Աշխատանք |
|---|---|
| 1 | Baseline, harness, `calls_smoke.bas`, resolver-ի կմախք |
| 2 | Resolver, `emitArguments`, `storeParameters`/`declareSubroutines` hardening |
| 3 | `CALL` lowering և structural թեստեր |
| 4 | `Apply` lowering և scalar արդյունքի թեստեր |
| 5 | Ձախից աջ կարգ, 0–5 արգումենտ, nested արտահայտություններ |
| 6 | Forward/recursive/mutual JIT թեստեր |
| 7 | Բացասական/անվտանգ սխալի թեստեր |
| 8 | Փաստաթղթեր, specs, book ch07 |
| 9 | Ամբողջական build/ctest/format, վերջնական ուղղումներ |
| 10 | Buffer/regression և acceptance-ի ձեռքով ստուգում |

Եթե ժամկետը սեղմ է, առաջինը կարելի է թողնել 5-արգումենտից ավելի
դեպքերի execution թեստերը, բայց `CALL`/`Apply`, ձախից աջ կարգը,
recursion-ը և անվտանգ `Error`-ը պարտադիր են։

### Փուլ 6 (ընթացիկ բաժանմամբ՝ Փուլ 3)․ `TEXT`, ownership և builtin-ներ

_Պլան (2026-12-04). Սա հաջորդ փուլն է։ Baseline-ը՝ `ctest` 9/9. Scalar
control flow-ը և user subroutine-ները ավարտված են, իսկ `TEXT`-ը,
զանգվածները և builtin-ները դեռ վերադարձնում են բացահայտ `Error`։_

> **Անվանման մասին.** `work-plan.md`-ում սա M4-ն է, իսկ ընթացիկ
> փուլային բաժանման մեջ՝ «Փուլ 3. `TEXT` և ownership»։ Զանգվածները
> հաջորդ փուլն են, նույնիսկ եթե `LEN(array)`-ը նույն builtin ընտանիքից է։

#### Նպատակ և սահման

Իրականացնել `TEXT` տիպի ամբողջական scalar lowering-ը և դրա հետ կապված
builtin-ները՝ ապահովելով ownership-ի ճիշտ կյանքը բոլոր control-flow
ուղիներում։

Փուլում **ՊԱՐՏԱՎՈՐ Է** աշխատեն.

- տեքստային լիտերալները և դատարկ տեքստը,
- `TEXT` local, parameter և function result storage-ը,
- `TEXT` փոփոխականի կարդալը,
- `LET`-ը՝ copy/move assignment-ով և self-assignment-ով,
- `DIM`-ը՝ հին արժեքի destroy-ով և դատարկ արժեքի վերականգնմամբ,
- `RETURN`-ը `TEXT` վերադարձնող ֆունկցիայում,
- `TEXT` արգումենտների փոխանցումը user subroutine-ներին,
- `&`-ը և `TEXT` համեմատությունները,
- temporary-ների release-ը սպառման կետում,
- cleanup-ը՝ named local/parameter-ների համար,
- `Print`, `Input`, `NUM`, `STR` և `LEN(TEXT)` builtin-ները։

Փուլում **ՉԵՆ** մտնում.

- զանգվածները, array indexing-ը և `LEN(array)`-ը,
- `TEXT` զանգվածի element-ների ownership-ը,
- object file, runtime link և native executable,
- CLI-ի `--emit-*` ռեժիմները,
- optimizer, debug info, JIT backend կամ cross-compilation,
- նոր լեզվական կանոններ կամ runtime ABI-ի փոփոխություն, եթե
  գործող ABI-ն բավարար է։

Զանգվածային ամեն ինչ այս փուլում **ՊԱՐՏԱՎՈՐ Է** վերադարձնի բացահայտ
`Error`, ոչ կիսատ IR։ Դա վերաբերում է նաև `LEN(array)`-ին և array
parameter-ներին։

#### Արդեն առկա հիմքը

- `RuntimeAbi`-ն արդեն սահմանում է `%avium.text`-ը՝
  `{ ptr data, sizeType length, i8 owned }` layout-ով, և բոլոր անհրաժեշտ
  runtime ֆունկցիաները.
  `avium_text_create`, `avium_text_copy`, `avium_text_copy_assign`,
  `avium_text_destroy`, `avium_text_move_assign`, `avium_text_concat`,
  `avium_text_compare`, `avium_text_length`, `avium_print`, `avium_input`,
  `avium_num`, `avium_str`, `avium_str_bool`։
- Runtime-ի text թեստերը (`avium.runtime.texts`) արդեն ծածկում են
  create/copy/copy_assign/destroy/move/concat/compare և self-assignment-ը։
- `RValue`-ն արդեն ունի `Text` kind և `owned` դրոշ։
- `Storage`-ն արդեն ունի `destroy` դրոշ, իսկ `FunctionFrame`-ը՝
  `textResult` դաշտը։
- `createFunctionType()`-ը արդեն գիտի, որ `TEXT` պարամետրը `ptr` է, իսկ
  `TEXT` վերադարձնող ֆունկցիայի առաջին պարամետրը՝ caller-ի result
  storage-ը։
- Scalar պարամետրերի slot-երը, entry/body/cleanup block-երը, `RETURN`-ի
  cleanup-ը, `IF`/`WHILE`/`FOR`-ը և user call-երը արդեն աշխատում են։
- `Text` հանգույցը, `TEXT` storage-ը, `TEXT` `LET`/`RETURN`-ը և
  builtin-ները դեռ unsupported են։ Այս փուլը լրացնում է հենց այդ բացը։

#### Տվյալների մոդելը և ownership-ի կանոնները

`TEXT` արժեքը LLVM-ում միշտ `%avium.text*` storage-ի ցուցիչ է, ոչ
struct արժեք։ `RValue::owned`-ը որոշում է՝ արդյոք արտահայտության
արդյունքը պետք է ազատվի սպառման կետում։

| Արտահայտություն | `owned` | Ինչու |
|---|---|---|
| `Text` literal | `false` | տվյալները static global-ում են |
| `Variable` (`TEXT`) | `false` | storage-ը պատկանում է local/parameter-ին |
| `Input()` | `true` | runtime-ը նոր buffer է ստեղծում |
| `STR(...)` | `true` | նոր buffer |
| `&` | `true` | `avium_text_concat`-ը նոր buffer է ստեղծում |
| user `TEXT` function-ի `Apply` | `true` | caller-ի temporary result storage |
| borrowed արգումենտ | `false` | caller-ը չի ոչնչացնում |
| owned արգումենտ | `true` | callee-ն պատճենելուց հետո caller-ը ազատում է |

Հիմնական կանոնները.

1. `DIM`-ը `TEXT` local-ի համար նախ `avium_text_destroy` է անում հին
   արժեքը, ապա պահում դատարկ, borrowed արժեք։
2. `LET`-ում borrowed արժեքը գրում է `avium_text_copy_assign`-ով, owned
   temporary-ն՝ `avium_text_move_assign`-ով։
3. `TEXT` parameter-ը entry-ում պատճենվում է `avium_text_copy`-ով և
   cleanup-ում ոչնչացվում է. callee-ն caller-ի storage-ը չի ոչնչացնում։
4. `TEXT` function-ի result storage-ը պատկանում է caller-ին. callee-ն այն
   cleanup-ում չի ոչնչացնում, այլ `RETURN`-ի պահին copy կամ move է անում
   մեջը։
5. Owned temporary-ն ազատվում է այն պահին, երբ վերջին անգամ սպառվում է.
   `LET`-ից, `RETURN`-ից, call-ից, `Print`-ից, `&`-ից, `LEN`/`NUM`-ից հետո։
6. Cleanup-ը զբաղվում է միայն named local/parameter-ներով. temporary-ները
   cleanup չեն հասնում, որովհետև ազատվում են իրենց սպառման կետում։
7. `avium_text_copy`-ն չի կարող կանչվել `result == source`-ով. parameter-ի,
   result-ի և temporary-ի slot-երը միշտ տարբեր են աղբյուրից։
8. `avium_text_copy_assign`-ը self-assignment-ի դեպքում no-op է, ուստի
   `LET s = s`-ը անվտանգ է։
9. Դատարկ տեքստը ունի վավեր, ոչ-`null` `data` ցուցիչ (static NUL byte),
   `length = 0`, `owned = false`։ Դա խուսափում է runtime-ի null-ային
   եզրերից և թույլ է տալիս ազատորեն copy անել դատարկ արժեքը։
10. `storeDefault(Text)`-ը pointer չի store անում `%avium.text` slot-ում.
    այն `load` է անում empty handle-ի struct-ը և `store` անում slot-ի
    struct արժեքը։ Սա կարևոր է, որովհետև `Storage.slot`-ը
    `alloca %avium.text` է, իսկ `RValue::value`-ը՝ `%avium.text*`։
11. Բոլոր temporary slot-երը հատկացվում են entry block-ում և
    վերօգտագործվում loop-ի իտերացիաներում. stack-ը loop-ում չի աճում։

#### Դիզայնի որոշումներ

1. **Լիտերալի ներկայացումը.** Ամեն եզակի տեքստի համար ստեղծվում է
   private constant `[N+1 x i8]` global՝ NUL-ավարտված բայթերով, և
   private constant `%avium.text` handle՝ `{ ptr @str, i64 N, i8 0 }`։
   `Text` արտահայտությունը վերադարձնում է handle-ի ցուցիչը՝
   `owned = false`։ Նույն բովանդակությունը cache-վում է և կրկին չի
   ստեղծվում։
2. **Դատարկ տեքստը.** Մեկ ընդհանուր `@avium.empty.str`՝ `[1 x i8]`
   զրոյով, և մեկ ընդհանուր `@avium.empty.text` handle՝
   `{ ptr @avium.empty.str, i64 0, i8 0 }`։
3. **Local/parameter storage.** `TEXT` local-ը և parameter-ը ստանում են
   `alloca %avium.text` entry-ում։ `Storage.destroy = true` է local-ի և
   parameter-ի համար. cleanup-ում կանչվում է `avium_text_destroy`։
4. **Function result storage.** `TEXT` վերադարձնող ֆունկցիայի առաջին
   պարամետրը caller-ի `%avium.text` temporary-ն է։ `FunctionFrame::textResult`
   պահում է այդ ցուցիչը։ Callee-ն result storage-ը cleanup-ում չի
   ոչնչացնում։
5. **Temporary slot-երը.** `FunctionFrame`-ում ավելանում է
   `NodeId -> llvm::AllocaInst*` քարտեզ։ `&`, `Input`, `STR` և
   `TEXT`-վերադարձնող `Apply`-ը ստանում են մեկ slot՝ իրենց հանգույցի
   ID-ով։ Slot-ը entry-ում է, loop-ում վերօգտագործվում է։
6. **Release-ը՝ սպառման կետում.** `release(RValue&)` helper-ը owned
   `TEXT`-ի համար կանչում է `avium_text_destroy` և մաքրում է `owned`
   դրոշը։ Այն կանչվում է ճիշտ մեկ անգամ՝ արտահայտությունը սպառելուց
   հետո։
7. **Builtin-ների dispatch-ը.** `CALL`/`Apply`-ը նախ ստանում են
   `SemanticModel`-ի `SymbolId`-ն և `SubroutineSymbol::builtin` դրոշը։
   Builtin-ը չի անցնում `resolveCallee`-ով և չի փնտրվում `_functions`-ում։
   `CALL Print`-ը մշակվում է `emit(Call&)`-ում, մյուսները՝
   `emit(Apply&)`-ում։ Ընտրությունը՝ canonical անունով և արգումենտի
   տիպով։
8. **Տիպերի վերաստուգում չկա.** Semantic-ը արդեն ստուգել է builtin-ների
   և user subroutine-ների արգումենտների քանակը/տիպերը։ Codegen-ը
   պահում է միայն phase-ի, binding-ի և LLVM-ի ներքին պաշտպանիչները։
9. **`LEN` overload-ը.** `LEN(TEXT)`-ը իջեցվում է
   `avium_text_length`-ի։ `LEN(array)`-ը այս փուլում բացահայտ `Error` է և
   կմիանա զանգվածների փուլում։
10. **`Print`-ը strict է.** `Print`-ը ընդունում է միայն `TEXT`։ `REAL`/
    `BOOL` արժեքը պետք է նախ `STR(...)`-ով վերածվի տեքստի։
11. **Գնահատման կարգը.** Արգումենտները և օպերանդները գեներացվում են
    ձախից աջ։ Owned temporary-ն ազատվում է այն բոլոր արգումենտներից հետո,
    որոնք դրանից օգտվել են։
12. **ABI-ն չի փոխվում.** Օգտագործվում են գործող `RuntimeAbi`
    հայտարարությունները։ Եթե պարզվի, որ պակասում է runtime ֆունկցիա,
    աշխատանքը պետք է կանգ առնի և առանձին թարմացվի ABI-ն ու
    `runtime/include/*.h`-ը, ոչ լուռ հորինվի նոր declaration։

#### Իրականացման քայլերը

##### Քայլ 0. Baseline և text թեստային հիմք

- Ստուգել `cmake --build build` և `ctest` baseline-ը (9/9)։
- `tests/test_codegen.hxx`-ում ավելացնել text-թեստերի helper-ներ.
  - `textFunction(compiled, name)`՝ `TEXT` վերադարձնող function-ի,
  - `runtimeCallIn(block, name)`՝ կոնկրետ `avium_*` կանչի,
  - `allocasOfType(function, type)`՝ `%avium.text` slot-երի,
  - `textGlobal(compiled, value)`՝ literal global/handle-ի ստուգման։
- JIT harness-ը ընդլայնել runtime-ով.
  - `avium-runtime` static library-ն կապակցել test executable-ին։
  - `ExecutionEngine::addGlobalMapping`-ով քարտեզագրել բոլոր
    `avium_*` ֆունկցիաները, որոնք օգտագործում են text թեստերը։
  - Ավելացնել `callText` helper, որը caller-ի `avium_text` storage-ով
    կանչում է generated `void(...)` ֆունկցիան և վերադարձնում
    `avium_text` struct-ը՝ ստուգելու `data`, `length`, `owned`։
  - `Print`/`Input`-ի համար նախատեսել առանձին process-level test կամ
    stdio redirection. Եթե JIT-ով stdio capture-ը անկայուն լինի,
    դրանք կթողնվեն native link փուլին, բայց structural թեստերը
    կմնան այստեղ։
- Ստեղծել `tests/text_smoke.bas`՝ literal, assignment, `&`, compare,
  `TEXT` function, parameter, `Print`, `STR`, `NUM`, `LEN` պարունակող
  scalar-only ծրագիր՝ հետագա execution թեստերի համար։

##### Քայլ 1. `TEXT` literal, empty handle և storage

- `IRCodeGen`-ում ավելացնել text literal cache և counter.
  - `textLiteral(std::string_view)` helper,
  - `emptyTextHandle()` helper,
  - `textTemporary(const Node&, std::string_view)` helper։
- Իրականացնել `emit(Text&)`, `defaultValue(Text)`, `storeDefault(Text)`։
  `storeDefault(Text)`-ը պետք է `load` անի empty handle-ի `%avium.text`
  struct-ը և `store` անի local slot-ի struct արժեքը, ոչ pointer-ը։
- `declareStorage()`-ը թույլատրել `TEXT` տիպը և ստեղծել
  `alloca %avium.text`։ Array-ը դեռ մերժել։
- `emit(Variable&)`-ը `TEXT`-ի համար վերադարձնի storage-ի ցուցիչը՝
  `owned = false`։
- `emit(Dim&)`-ը `TEXT`-ի համար անի destroy + empty default։
- `collectStorage`-ը պետք է `TEXT` local/parameter slot-երը հատկացնի
  entry-ում, բայց array-ները դեռ մերժի։
- Թեստեր.
  - literal global-ը private constant է, handle-ը՝ `owned = 0`,
  - նույն տեքստը երկու անգամ նույն global-ն է տալիս,
  - դատարկ տեքստը մեկ ընդհանուր handle ունի,
  - `TEXT` local-ը `alloca %avium.text` է,
  - `DIM`-ը destroy + empty store է գեներացնում,
  - `TEXT` variable-ը load չի անում struct-ը, այլ վերադարձնում է pointer։

##### Քայլ 2. `TEXT` `LET`, assignment և cleanup

- `emit(Let&)`-ում `TEXT` դեպքը.
  - RHS `RValue`-ը պետք է լինի `Text`,
  - `owned`-ի դեպքում՝ `avium_text_move_assign(slot, value)`,
  - borrowed-ի դեպքում՝ `avium_text_copy_assign(slot, value, line)`,
  - owned արժեքը move-ից հետո այլևս չի release-վում։
- `Storage.destroy`-ը դնել `true` `TEXT` local/parameter-ների համար։
- `emitCleanup()`-ում `storageOrder`-ի հակառակ հերթականությամբ
  `avium_text_destroy` կանչել `destroy == true` slot-երի համար։
- `TEXT` result storage-ը cleanup-ում չոչնչացնել. այն callee-ի storage-ում
  չկա։
- Թեստեր.
  - borrowed → `copy_assign`,
  - owned → `move_assign`,
  - self-assignment → `copy_assign` և no-op runtime-ում,
  - `DIM` loop-ում → հին արժեքի destroy, leak չկա,
  - cleanup-ը destroy է անում միայն local/parameter-ները՝ հակառակ
    հերթականությամբ։

##### Քայլ 3. `TEXT` պարամետրեր, return ABI և user calls

- `emit(Subroutine&)`-ից հեռացնել `TEXT` return-ի արգելքը։
- `TEXT` վերադարձնող ֆունկցիայի համար.
  - `_frame->textResult = function->getArg(0)`,
  - scalar `returnSlot` չհատկացնել,
  - `emitCleanup()`-ում `ret void`։
- `storeParameters()`-ը.
  - `TEXT` result-ով ֆունկցիայի դեպքում բաց թողնել առաջին result arg-ը,
  - `TEXT` parameter-ի համար `avium_text_copy(slot, arg, line)`,
  - scalar parameter-ի համար նախկին `store`-ը,
  - `arg_size`-ը հաշվել result pointer-ով։
- `emit(Return&)`-ում `TEXT`.
  - `owned` արժեքը՝ `avium_text_move_assign(textResult, value)`,
  - borrowed արժեքը՝ `avium_text_copy(textResult, value, line)`,
  - ապա branch cleanup։
- `resolveCallee()`-ից հեռացնել `TEXT` return/parameter-ի phase-արգելքը,
  բայց պահել array parameter-ի արգելքը։
- `emit(Apply&)`-ում user `TEXT` ֆունկցիայի համար.
  - entry-ում `textTemporary(node, "text.call.result")`,
  - `CreateCall(function, {resultSlot, args...})`,
  - owned Text արգումենտների release call-ից հետո,
  - վերադարձնել `RValue::text(resultSlot, resultType, true)`։
- `emit(Call&)`-ը պետք է աջակցի `TEXT` արգումենտներով user procedure-ներին.
  արգումենտները փոխանցվում են storage pointer-ով, callee-ն entry-ում
  պատճենում է, caller-ը owned temporary-ները release է անում call-ից հետո։
- Թեստեր.
  - `TEXT` function signature-ի առաջին պարամետրը `ptr` է, return-ը՝ `void`,
  - parameter-ի entry copy,
  - result-ի move/copy,
  - `LET x = TextFunc()`,
  - `RETURN TextFunc()`,
  - `Print`-ին փոխանցվող `TEXT` արդյունք,
  - nested `TEXT` calls,
  - `TEXT` parameter-ի mutation-ը չի փոխում caller-ին։

##### Քայլ 4. `&`, համեմատություններ և temporary-ներ

- `emit(Binary&)`-ում.
  - `Conc`: երկու օպերանդները `TEXT`, result temporary՝
    `avium_text_concat(temp, left, right, line)`, ապա release արեք owned
    օպերանդները, վերադարձրեք `RValue::text(temp, resultType, true)`։
  - `Eq`, `Ne`, `Lt`, `Le`, `Gt`, `Ge`: `avium_text_compare(left, right)`,
    ապա `icmp eq/ne/slt/sle/sgt/sge`՝ 0-ի հետ, release owned օպերանդները,
    վերադարձրեք `BOOL` scalar։
- `TEXT` համեմատությունը պետք է լինի բովանդակությամբ, ոչ pointer-ով։
- `&`-ի արդյունքը՝ owned temporary. Այն չի կարող լինել operand-ներից
  մեկի storage-ը։
- Թեստեր.
  - `avium_text_concat`-ի կանչը և արգումենտների հերթականությունը,
  - `avium_text_compare`-ի կանչը և `icmp` predicate-ը,
  - `s & "x"`, `"x" & s`, `s & t`,
  - owned operand-ի release concat/compare-ից հետո,
  - nested `&` և loop-ի մեջ temporary-ի վերօգտագործում։

##### Քայլ 5. Builtin-ներ

`emit(Apply&)`-ը և `emit(Call&)`-ը բաժանել երկու ճյուղի.

1. `SubroutineSymbol::builtin == true` → `emitBuiltin(...)`,
2. հակառակ դեպքում → user call։

Builtin-ների աղյուսակը.

| Builtin | Կանչ | Lowering |
|---|---|---|
| `Print(TEXT)` | `CALL Print x` | `avium_print(x, line)`, owned `x`-ը release անել հետո |
| `Input()` | `Apply` | temp, `avium_input(temp, line)`, վերադարձնել owned Text |
| `NUM(TEXT)` | `Apply` | `avium_num(x, line)`, release owned `x`, վերադարձնել `REAL` |
| `STR(REAL)` | `Apply` | temp, `avium_str(temp, value, line)`, վերադարձնել owned Text |
| `STR(BOOL)` | `Apply` | temp, `avium_str_bool(temp, value, line)`, վերադարձնել owned Text |
| `LEN(TEXT)` | `Apply` | `avium_text_length(x)`, release owned `x`, վերադարձնել `REAL` |
| `LEN(array)` | `Apply` | այս փուլում՝ բացահայտ `Error` |

Պահանջներ.

- `Print`-ը procedure է և կանչվում է միայն `CALL`-ով. `Apply`-ով
  `Print`-ը semantic-ը մերժում է, codegen-ը՝ պաշտպանիչ `Error`։
- `STR`-ի `REAL`/`BOOL` տարբերակը ընտրվում է արգումենտի `RValue` տիպով։
- `LEN`-ի `TEXT`/array տարբերակը ընտրվում է արգումենտի տիպով. array-ը
  դեռ unsupported է։
- Source line-ը փոխանցվում է այն runtime ֆունկցիաներին, որոնք ընդունում
  են `line`։
- Owned արգումենտի release-ը կատարվում է runtime call-ից հետո։
- `Input`/`STR` result storage-ը caller-ի temporary է և owned է։
- Builtin-ի `Apply`-ի արդյունքը սպառվում է նույն կանոններով, ինչ user
  `TEXT` call-ի արդյունքը։

Թեստեր.

- structural՝ ճիշտ runtime function, արգումենտների քանակ/տիպ, line,
  result temp, release call,
- execution՝ `NUM`, `STR(REAL)`, `STR(BOOL)`, `LEN(TEXT)`,
- `CALL Print "Hello, world!"`՝ stdout capture-ով կամ process-level test-ով,
- `Input`՝ stdin feed-ով,
- `LEN(array)`՝ բացահայտ `Error`։

##### Քայլ 6. Control flow, cleanup և ownership-ի եզրեր

- Ստուգել `TEXT` local/parameter-ների cleanup-ը.
  - nested `IF`/`WHILE`/`FOR`,
  - early `RETURN`,
  - loop-ում `DIM` և վերագրում,
  - `RETURN` `TEXT` ֆունկցիայից,
  - `RETURN` procedure-ից հետո անհասանելի `TEXT` կոդ։
- Ստուգել temporary-ների release-ը բոլոր ուղիներում.
  - `LET`-ից հետո,
  - `RETURN`-ից հետո,
  - call-ի արգումենտից հետո,
  - `Print`-ից հետո,
  - `&`-ից և compare-ից հետո,
  - `LEN`/`NUM`-ից հետո։
- Ստուգել, որ borrowed արժեքը երբեք չի release-վում։
- Ստուգել, որ cleanup-ը temporary չի ոչնչացնում (կրկնակի free չկա)։
- Ստուգել, որ `TEXT` function-ի result storage-ը callee-ի cleanup-ում չի
  ոչնչացվում։
- Թեստերը գործարկել ASan/LSan build-ով.

##### Քայլ 7. Փաստաթղթեր և վերջնական ընդունում

- Թարմացնել `specs/10-ircodegen-spec.md`-ը.
  - `TEXT`/builtin-ների status-ը,
  - 8-րդ բաժնի `Text`/`Apply`/`Binary` տողերը,
  - 11–14-րդ բաժինների ընթացիկ վիճակը,
  - 17.2 test matrix-ը,
  - 18-րդ բաժնի իրականացված/մնացած ցանկերը։
- Թարմացնել `specs/README.md`-ը և `AGENTS.md`-ը։
- Թարմացնել `work-plan.md`-ի M4 կետերը և `ir-codegen-plan.md`-ի այս
  փուլի կարգավիճակը։
- Գործարկել.
  - `cmake --build build`,
  - `ctest --test-dir build --output-on-failure`,
  - `clang-format --dry-run --Werror ...`,
  - `-DAVIUM_SANITIZE=address,undefined` build-ով text թեստերը։

#### Թեստերի մատրից

| Մակարդակ | Ինչ է ստուգվում | Թեստ |
|---|---|---|
| Structural | literal global/handle, empty handle, `%avium.text` alloca | `codegen_text_test.cxx` |
| Structural | `TEXT` variable/`DIM`/`LET` copy/move/destroy | `codegen_text_test.cxx` |
| Structural | `TEXT` parameter copy և function result ABI | `codegen_text_test.cxx` |
| Structural | `&`, `compare`, builtin runtime calls, line args | `codegen_text_test.cxx` |
| Execution | literal, assignment, self-assignment, concat, compare | `codegen_execution_test.cxx` կամ `text_execution_test.cxx` (JIT + runtime mapping) |
| Execution | `TEXT` parameter/return, nested calls, loop-ի temporary | նույնը |
| Execution | `NUM`, `STR`, `LEN(TEXT)` | նույնը |
| Process-level | `Print` stdout, `Input` stdin | առանձին CTest |
| Negative | `LEN(array)`, array parameter, missing binding | `codegen_text_test.cxx` |
| Sanitizer | local/parameter/temporary ownership, loops, early return | ASan/LSan build |
| Runtime | text create/copy/assign/destroy/move/concat/compare | գործող `avium.runtime.texts` |

Մեծ IR snapshot-ներ **ՉՊԵՏՔ Է** օգտագործվեն. բավարար են
`verifyModule`-ը, runtime call-ի թիրախը/արգումենտները, block-երի
հերթականությունը և JIT արժեքները։

#### Ընդունման չափանիշ

1. `Hello, world!`-ը գեներացնում և կատարում է `Print`-ով՝ առանց
   ownership-ի սխալի։
2. `TEXT` literal-ը, local-ը, parameter-ը և function result-ը աշխատում են
   վավեր IR-ով և ճիշտ արժեքներով։
3. `LET`-ը ճիշտ է անում copy/move assignment, ներառյալ self-assignment-ը։
4. `DIM`-ը loop-ում չի leak-ում. cleanup-ը ոչնչացնում է named
   local/parameter-ները մեկ անգամ։
5. `&`-ը և `TEXT` համեմատությունները տալիս են ճիշտ արդյունք։
6. `TEXT` վերադարձնող user function-ը և `TEXT` արգումենտներով call-երը
   աշխատում են, caller-ը owned temporary-ները ազատում է ճիշտ պահին։
7. `Print`, `Input`, `NUM`, `STR`, `LEN(TEXT)`-ը գեներացնում են ճիշտ
   runtime կանչեր և source line։
8. `LEN(array)`-ը և array parameter-ները վերադարձնում են բացահայտ
   `Error`, ոչ crash կամ invalid IR։
9. Բոլոր text թեստերը անցնում են ASan/LSan-ով. չկան leak, double-free կամ
   use-after-free։
10. `ctest`-ը, `clang-format`-ը և `verifyModule`-ը մաքուր են։

#### Ռիսկեր և մեղմացում

1. **Double release / leak.** Ամեն owned temporary պետք է release-վի ճիշտ
   մեկ անգամ։ Լուծում՝ `release` helper, `owned` դրոշի մաքրում, structural
   թեստեր release call-երի քանակի համար, ASan/LSan։
2. **`LET` self-assignment.** `LET s = s`-ը չպետք է destroy անի source-ը։
   Լուծում՝ borrowed-ի համար `copy_assign`, որը self-ում no-op է։
3. **Owned temporary-ի օգտագործումը move-ից հետո.** Move-ից հետո source-ը
   դատարկ է. այն այլևս չպետք է release-վի։ Լուծում՝ `RValue.owned = false`
   move-ից հետո։
4. **`TEXT` function result storage-ի սեփականությունը.** Callee-ն չպետք է
   destroy անի caller-ի result storage-ը։ Լուծում՝ այն `Storage`-ում չգրանցել
   և cleanup-ում չընդգրկել։
5. **Parameter copy-ն ու result copy-ն տարբեր գործողություններ են.**
   parameter-ը entry-ում `copy` է, result-ը՝ `RETURN`-ի պահին copy/move։
   Լուծում՝ առանձին helper-ներ և թեստեր։
6. **`avium_text_copy`-ի `result == source` սխալը.** Բոլոր copy-ների
   slot-երը պետք է տարբեր լինեն source-ից. self-assignment-ի համար
   օգտագործել `copy_assign`։
7. **Loop-ում temporary-ների accumulation.** Բոլոր temporary slot-երը
   entry-ում են և վերօգտագործվում են. release-ը՝ ամեն իտերացիայում։
8. **`&`/compare-ի operand-ների release-ը.** Owned operand-ը պետք է
   release-վի runtime call-ից հետո, բայց ոչ մինչև այն օգտագործվի։
9. **`Print`-ի owned արգումենտը.** `Print`-ը սեփականություն չի վերցնում.
   owned temporary-ն պետք է release-վի `avium_print`-ից հետո։
10. **`Input`/`STR` result storage-ը.** Այն caller-ի temporary է, ոչ
    callee-ի local. պետք է release-վի սպառման կետում։
11. **`LEN(array)`-ի շփոթությունը.** Տիպով ընտրել `TEXT` տարբերակը,
    array-ի դեպքում՝ բացահայտ `Error` մինչև զանգվածների փուլը։
12. **`STR`-ի overload-ը.** `REAL`-ի և `BOOL`-ի համար տարբեր runtime
    ֆունկցիաներ են. ընտրել `RValue` տիպով, ոչ AST-ի անունով։
13. **JIT-ի runtime symbol-ները.** Text թեստերը չեն աշխատի առանց
    `avium_*` function mapping-ի։ Լուծում՝ `addGlobalMapping` և runtime
    library-ի link թեստային target-ին։
14. **ASan/LSan-ը JIT-ի հետ.** Generated code-ը instrumented չէ, բայց
    runtime-ի allocation-ները տեսանելի են, եթե runtime-ը և test-ը
    կառուցված են sanitizer-ով։ Լուծում՝ առանձին sanitizer build և
    runtime-ի նույն կոնֆիգուրացիա։
15. **`Print`/`Input`-ի stdio capture-ը.** JIT-ով stdout/stdin capture-ը
    կարող է platform-կախված լինել։ Եթե անկայուն լինի, թողնել
    process-level/native link փուլին, բայց structural և runtime unit
    թեստերը պահել այստեղ։

#### Փոփոխվող ֆայլերը

| Ֆայլ | Փոփոխություն |
|---|---|
| `src/ircodegen.hxx` | text literal/temporary helper-ներ, `FunctionFrame::temporaries`, `RValue` release/ownership helper-ներ, builtin dispatch |
| `src/ircodegen.cxx` | `Text`, `Variable`, `Dim`, `Let`, `Return`, `Binary`, `Apply`, `Call`, `emitCleanup`, `storeParameters`, `resolveCallee`, builtin lowering |
| `src/runtimeabi.*` | հավանաբար ոչ մի փոփոխություն. միայն եթե բացահայտվի պակասող runtime function |
| `tests/test_codegen.hxx` | text function/runtime call/global/allocas helper-ներ, JIT runtime mapping |
| `tests/codegen_text_test.cxx` | նոր structural և negative text թեստեր |
| `tests/codegen_execution_test.cxx` կամ `tests/text_execution_test.cxx` | text/ownership execution թեստեր |
| `tests/text_smoke.bas` | text/ownership smoke ծրագիր |
| `tests/CMakeLists.txt` | նոր test file, runtime link, sanitizer-friendly configuration |
| `specs/10-ircodegen-spec.md` | text/builtin status, lowering աղյուսակ, test matrix, current state |
| `specs/README.md` | CodeGen-ի ընթացիկ վիճակ |
| `work-plan.md` | M4-ի կետերի փակում և հաջորդ քայլ |
| `ir-codegen-plan.md` | այս պլանի կարգավիճակի թարմացում |
| `AGENTS.md` | codegen-ի հնարավորությունների նկարագրություն |

`runtime/`-ը **ՉՊԵՏՔ Է** փոխվի, քանի դեռ text թեստերը չբացահայտեն իրական
ABI/վարքի թերություն։ Փոփոխության դեպքում պարտադիր են
`runtime/include/*.h`, `RuntimeAbi`, ABI թեստը և runtime C թեստերը։

### Փուլ 7․ զանգվածներ

- `DIM`-ի size expression-ը հաշվարկել մեկ անգամ, հին descriptor-ը ոչնչացնել և
  կանչել `avium_array_create`-ը element tag-ով ու source line-ով։
- Չափի ամբողջ, դրական ու ներկայացնելի լինելը, allocation-ը և element-ների
  սկզբնարժեքավորումը թողնել runtime-ին։
- `a[i]`-ի հասցեն ստանալ համապատասխան typed accessor-ով։ Runtime-ն է ստուգում
  descriptor-ը, element type-ը, index-ի ամբողջ լինելն ու սահմանները։
- Իրականացնել array element load/store-ը և `LEN(array)`-ը։
- Cleanup-ում ոչնչացնել local array-ները, բայց ոչ borrowed parameter-ները։
- Թեստավորել dynamic ու կրկնվող `DIM`-ը, բոլոր element type-երը, parameter-ով
  փոխանցումը և size/index runtime սխալները։

### Փուլ 8․ CLI և ամբողջական ինտեգրում

- Ավելացնել հստակ ելքային ռեժիմներ՝

  ```text
  prunus --emit-ast source.bas
  prunus --emit-llvm source.bas
  prunus --emit-llvm -o output.ll source.bas
  ```

- Հետո ավելացնել object file-ի ու executable-ի ստեղծումը և runtime-ի հետ
  կապակցումը։
- `examples/*.bas` ֆայլերը բաժանել expected-success և expected-diagnostic
  խմբերի ու ավելացնել IR smoke tests։
- Ընտրված ծրագրերը գործարկել native executable-ով կամ JIT-ով և ստուգել stdout-ը,
  stderr-ը և exit status-ը։
- Text/array ownership-ի end-to-end դեպքերը գործարկել AddressSanitizer և
  LeakSanitizer-ով։
- Implementation-ին զուգահեռ լրացնել `book/ch07-llvm-ir.md`-ը։

## Թեստավորման կանոնները

- Ամեն գեներացված module անցնում է `llvm::verifyModule()`։
- Unit test-երը ստուգում են function signature-ները, `%avium.text` layout-ը,
  basic block-երը, runtime call-երը, PHI-ները և short-circuit-ը։
- Մեծ LLVM IR snapshot-ների փոխարեն կիրառվում են verifier, կառուցվածքային
  ստուգումներ և փոքր կայուն IR հատվածներ։
- End-to-end շղթան է `.bas → .ll → object → runtime link → execution`։
- Պարտադիր եզրային դեպքերն են early return-ը, text overwrite/self-assignment-ը,
  owned/borrowed text argument-ը, text return-ը, array parameter mutation-ը,
  invalid size/index-ը, positive/negative `FOR STEP`-ը, short-circuit-ի
  չկատարվող աջ կողմը, `NaN`, infinity, signed zero և recursive/forward call-ը։
- Runtime ABI-ի C թեստերը մնում են առանձին և լրացվում են սահմանային արժեքների ու
  error exit-երի դեպքերով։

## Ավարտված լինելու չափանիշները

Պլանը ավարտված է, երբ Կեռասի բոլոր գործողությունները, control-flow
կառուցվածքները, user subroutine-ները, builtin-ները և զանգվածները ստանում են
վավեր LLVM IR, ownership/cleanup-ը ճիշտ է բոլոր կատարման ուղիներում, հաջող
օրինակները հասնում են execution փուլին, runtime սխալներն ունեն կանխատեսելի
վարք, իսկ compiler-ի և runtime-ի ամբողջ CTest փաթեթն անցնում է։
