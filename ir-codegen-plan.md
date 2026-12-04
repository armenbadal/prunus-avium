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
| 4 | User subroutine-ներ | `CALL`, `Apply`, արգումենտների փոխանցում, forward/recursive calls, `TEXT` result ABI | recursion, mutual calls, բազմաթիվ արգումենտներ |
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
Text/array storage-ը, user subroutine-ների կանչերը և `TEXT` վերադարձը դեռ
վերադարձնում են բացահայտ `Error`։ Հաջորդը Փուլ 5-ն է՝ user subroutine-ների
կանչերը։ `book/ch07-llvm-ir.md`-ը լրացվում է implementation-ին զուգահեռ։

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
Փուլ 1-ը փակված է. հաջորդը Փուլ 5-ն է՝ user subroutine-ների կանչերը։_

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

- `CALL`-ը գեներացնել որպես procedure call։ `REAL`/`BOOL` վերադարձնող `Apply`-ն
  օգտագործում է call-ի անմիջական արդյունքը։
- `TEXT` վերադարձնող `Apply`-ի համար caller-ը հատկացնում է դատարկ temporary
  storage և փոխանցում այն որպես առաջին result pointer։
- `REAL`/`BOOL` argument-ները փոխանցել արժեքով, `TEXT` argument-ները՝ storage-ի
  հասցեով, array-ները՝ borrowed descriptor pointer-ով։
- Callee-ն ընտրել `SemanticModel`-ի `SymbolId`-ով։
- Թեստավորել recursive/mutual կանչերը, մի քանի argument-ը և function result-ի
  օգտագործումը մեծ expression-ում։

### Փուլ 6․ runtime, builtin-ներ և `TEXT`

- Text `&`, `=`, `<>`, `<`, `<=`, `>` և `>=` գործողությունները իջեցնել runtime
  կանչերի։ Համեմատությունը բովանդակությամբ է, ոչ pointer-ով։
- Լուծված builtin symbol-ով իջեցնել `Print`, `Input`, `NUM`, `STR` և
  `LEN(TEXT)` builtin-ները՝ անհրաժեշտ runtime կանչերին source line փոխանցելով։
- Իրականացնել text `LET`, argument, return և temporary ownership-ի copy/move
  կանոնները։
- Cleanup-ում ոչնչացնել բոլոր owned text local-ներն ու temporary-ները։
- Թեստավորել overwrite/self-assignment-ը, owned/borrowed argument-ները, text
  return-ը և բոլոր control-flow ուղիների cleanup-ը։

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
