# AST մոդուլի սպեցիֆիկացիա

**Կարգավիճակ՝** ամբողջական
**Իրականացման կարգ՝** 01
**Սկզբնաղբյուր՝** `src/ast.hxx`
**Թեստեր՝** `tests/ast_test.cxx`
**Նորմատիվ հիմք՝** [`99-syntax.md`](99-syntax.md), [`00-language.md`](00-language.md)

## 1. Նպատակը և սահմանը

AST-ը Կեռաս ծրագրի վերացական շարահյուսական ծառն է։ Այն Parser-ի արդյունքն է
և semantic analyzer-ի, codegen-ի ու AST գործիքների միակ մուտքը։ Ծառը
ներկայացնում է ծրագրի **կառուցվածքը**, ոչ դրա իմաստային լուծումը։

AST մոդուլը **չի** պարունակում.

- անունների լուծման արդյունքներ,
- տիպերի ստուգման արդյունքներ կամ արտահայտությունների տիպեր,
- սիմվոլների աղյուսակ կամ `SymbolId`-ներ,
- կոդի գեներացիայի վիճակ,
- աղբյուրի տեքստի սկզբնական հատվածներ կամ սյունակներ,
- visitor-ներ կամ անցումների (traversal) ենթակառուցվածք։

## 2. Կախվածություններ և տվյալների հոսք

```text
Parser ──► Program (unique ownership)
                 │
                 ├──► SemanticAnalyzer (read-only)
                 │         │
                 │         └──► SemanticModel (NodeId → SymbolId/Type)
                 │
                 ├──► AstLisp (read-only)
                 └──► IRCodeGen (read-only, semantically valid only)
```

AST-ը **ՊԱՐՏԱՎՈՐ Է** մնա անփոփոխ parse-ից հետո։ Semantic-ը և codegen-ը
կարդում են այն, իսկ իրենց արդյունքները պահում են արտաքին կառուցվածքներում։

## 3. Հիմնական տիպերը

```cpp
using Position = std::uint32_t;
using NodeId = std::uint64_t;

enum class NodeKind : std::uint8_t;
enum class Operation : std::uint8_t;

class Node;
class Expression;
class Statement;
class Type;
class ScalarType;
class ArrayType;
```

### 3.1. `NodeKind`-ի ամբողջական ցանկը

| Խումբ | `NodeKind` |
|---|---|
| Հատուկ | `Empty` |
| Արտահայտություններ | `Boolean`, `Number`, `Text`, `Variable`, `Unary`, `Binary`, `Apply` |
| Տիպեր | `ScalarType`, `ArrayType` |
| Հրամաններ | `Sequence`, `Dim`, `Let`, `If`, `IfBranch`, `While`, `For`, `Call`, `Return` |
| Ծրագիր | `Subroutine`, `Program` |

### 3.2. `Operation`-ի ամբողջական ցանկը

| Կատեգորիա | `Operation` |
|---|---|
| Թվաբանություն | `Add`, `Sub`, `Mul`, `Div`, `Quot`, `Mod`, `Pow` |
| Համեմատություն | `Eq`, `Ne`, `Gt`, `Ge`, `Lt`, `Le` |
| Տրամաբանություն | `And`, `Or`, `Not` |
| Տեքստ | `Conc` |
| Ինդեքս | `Index` |
| Հատուկ | `None` |

## 4. `Node`-ի պայմանագիրը

```cpp
class Node {
public:
    Node();
    Node(NodeKind kind, Position line);
    virtual ~Node() = default;

    NodeId id() const noexcept;
    const NodeKind kind{NodeKind::Empty};
    const Position line{0};
};
```

Պահանջներ.

1. Ամեն իրական հանգույց **ՊԱՐՏԱՎՈՐ Է** ունենա ճիշտ `NodeKind` և
   աղբյուրի տող (`line >= 1`), բացառությամբ `scalarType()`-ի ստատիկ
   տիպերի, որոնք ունեն `line == 0` և աղբյուրի հանգույց չեն։
2. `id()`-ն **ՊԱՐՏԱՎՈՐ Է** լինի եզակի գործընթացի սահմաններում և չկրկնվի։
   ID-ները սկսվում են 1-ից և աճում են հանգույցի ստեղծման հերթականությամբ։
3. `kind`-ը և `line`-ը `const` են. դրանք չեն փոխվում ստեղծումից հետո։
4. `Node`-ը պոլիմորֆ է, բայց AST-ը չի օգտագործում visitor կամ RTTI-ի
   վրա հիմնված դիսպետչինգ. դիսպետչինգը `kind`-ով է։
5. `NodeId`-ն **ՉՊԵՏՔ Է** օգտագործվի որպես հարաբերական դիրք կամ
   երաշխավորված համարակալում. այն միայն նույնականացուցիչ է։
6. Ներկա իրականացումը `_nextId`-ը պահում է որպես `inline static`
   հաշվիչ։ Զուգահեռ parse-երը մեկ գործընթացում **ՉԵՆ** աջակցվում, քանի
   դեռ հաշվիչը ատոմիկ չէ։

## 5. Տիպերի մոդելը

```cpp
class Type : public Node {
public:
    bool isArray() const noexcept;
    virtual const ScalarType& base() const noexcept = 0;
};

class ScalarType final : public Type {
public:
    enum class Name { Real, Text, Bool };
    const Name _name;
};

class ArrayType final : public Type {
public:
    const ScalarType::Ptr _base;
    const Expression::Ptr _size; // nullptr = բաց զանգված
    bool isOpen() const noexcept;
};

bool operator==(const Type& left, const Type& right) noexcept;
```

Պահանջներ.

1. `ScalarType`-ը ներկայացնում է `REAL`, `TEXT` կամ `BOOL`։
2. `ArrayType`-ը **ՊԱՐՏԱՎՈՐ Է** ունենա սկալյար բազային տիպ. բազմաչափ
   զանգվածներ չկան։
3. `_size == nullptr`-ը նշանակում է բաց զանգված և թույլատրելի է միայն
   ենթածրագրի պարամետրի դեպքում։
4. `_size`-ը արտահայտություն է, ոչ հաշվարկված արժեք. Parser-ը և AST-ը
   չեն գնահատում այն։
5. `Type::operator==`-ը համեմատում է **միայն** զանգվածայինությունը և
   բազային սկալյար անունը. չափը չի մասնակցում հավասարությանը։ Սա
   միտումնավոր է, որպեսզի նույն տիպի բաց և փակ զանգվածները
   համապատասխանեն պարամետրերին։ Չափի վավերությունը ստուգվում է
   semantic/runtime-ում։
6. `ScalarType::Name`-ը **ՉՊԵՏՔ Է** օգտագործվի որպես լարային ներկայացում.
   ձևաչափման համար կա `formatters.hxx`-ի հատուկացում։

## 6. Արտահայտությունների հանգույցները

| Դաս | Դաշտեր | Ինվարիանտ |
|---|---|---|
| `Boolean` | `bool _value` | `TRUE`/`FALSE` |
| `Number` | `double _value` | արդեն փոխարկված թիվ |
| `Text` | `std::string _value` | առանց չակերտների, առանց escape-ի |
| `Variable` | `std::string _name` | աղբյուրի անունը անփոփոխ |
| `Unary` | `Operation _operation`, `Expression::Ptr _operand` | գործողությունը `Add`, `Sub` կամ `Not` |
| `Binary` | `Operation _operation`, `Expression::Ptr _left`, `_right` | գործողությունը՝ բինարներից մեկը կամ `Index` |
| `Apply` | `std::string _callee`, `std::vector<Expression::Ptr> _arguments` | զանգվածի արգումենտների հաջորդականությունը՝ ըստ աղբյուրի |

Պահանջներ.

1. `Number`-ը պահում է արդեն փոխարկված `double` արժեք. Parser-ը
   պատասխանատու է փոխարկման և սխալի համար։
2. `Text`-ը պահում է լիտերալի բովանդակությունը՝ առանց բացող/փակող
   չակերտների։ Ներսի `"` և նոր տող չեն կարող լինել Scanner-ի կանոններով։
3. `Variable`-ի և `Apply`-ի/`Call`-ի անունները պահվում են որպես
   `std::string`։ Դրանք **ՉՊԵՏՔ Է** փոխարինվեն `SymbolId`-ով AST-ում. կապը
   պահվում է `SemanticModel`-ում։
4. `Unary`-ի և `Binary`-ի օպերանդները երբեք `nullptr` չեն վավեր
   ծառում։ Սխալ վերականգնման placeholder-ը `Number(0.0)` է, ոչ
   `nullptr`։
5. `Binary`-ը չի պահում լրացուցիչ տիպ կամ արդյունք. դա semantic-ի
   արդյունք է։

## 7. Հրամանների և ծրագրի հանգույցները

### 7.1. `Sequence`

```cpp
class Sequence final : public Node {
public:
    const std::vector<Statement::Ptr> _items;
};
```

- `_items`-ը կարող է դատարկ լինել։
- `Sequence`-ը չի ստեղծում նոր տեսանելիության տիրույթ. Կեռասում բոլոր
  լոկալ անունները ենթածրագրի տիրույթում են։

### 7.2. `Dim` և `Parameter`

```cpp
class Dim final : public Statement {
public:
    const std::string _name;
    const Type::Ptr _type;
};
using Parameter = Dim;
```

- `Dim`-ը ներկայացնում է և՛ `DIM` հրամանը, և՛ ենթածրագրի պարամետրը։
  Տարբերությունը որոշվում է կոնտեքստով, ոչ առանձին դասով։
- Պարամետրի `_type`-ը կարող է լինել `ScalarType` կամ բաց `ArrayType`։
- `Dim`-ի `_type`-ը վավեր ծրագրում միշտ ոչ-`nullptr` է. սխալ տիպով
  հայտարարությունը Parser-ը բաց է թողնում։

### 7.3. `Let`

```cpp
class Let final : public Statement {
public:
    const Variable::Ptr _variable;
    const Expression::Ptr _index; // nullptr = պարզ փոփոխական
    const Expression::Ptr _value;
};
```

- `_index == nullptr`-ը պարզ վերագրում է. հակառակ դեպքում՝ զանգվածի
  տարրի վերագրում։
- `_value`-ը երբեք `nullptr` չէ վավեր ծառում։
- `_variable`-ը պահում է անունը, ոչ սիմվոլը։

### 7.4. `If`, `IfBranch`

```cpp
class IfBranch final : public Node {
public:
    const Expression::Ptr _condition;
    const Sequence::Ptr _body;
};

class If final : public Statement {
public:
    const std::vector<IfBranch::Ptr> _branches;
    const Sequence::Ptr _alternative; // nullptr = ELSE չկա
};
```

- `_branches`-ը վավեր ծառում ունի առնվազն մեկ տարր։
- `_alternative == nullptr`-ը նշանակում է `ELSE`-ի բացակայություն։
- `IfBranch`-ը `Node` է, ոչ `Statement`, քանի որ այն չի կարող
  ինքնուրույն հանդիպել հրամանի դիրքում։

### 7.5. `While`

```cpp
class While final : public Statement {
public:
    const Expression::Ptr _condition;
    const Sequence::Ptr _body;
};
```

- Երկուսն էլ ոչ-`nullptr` են վավեր ծառում։

### 7.6. `For`

```cpp
class For final : public Statement {
public:
    const Variable::Ptr _parameter;
    const Expression::Ptr _begin;
    const Expression::Ptr _end;
    const Number::Ptr _step;
    const Sequence::Ptr _body;
};
```

- `_step`-ը **ՊԱՐՏԱՎՈՐ Է** լինի `Number` (ոչ կամայական արտահայտություն),
  քանի որ քերականությունը թույլ է տալիս միայն նշան + թվային լիտերալ։
- Լռելյայն քայլը `+1.0` է. Parser-ը միշտ ստեղծում է `Number`։
- `_parameter`-ը պահում է հաշվիչի անունը. դրա `SymbolId`-ը գրվում է
  semantic-ի արդյունքում։

### 7.7. `Call`

```cpp
class Call final : public Statement {
public:
    const std::string _callee;
    const std::vector<Expression::Ptr> _arguments;
};
```

- `_arguments`-ը կարող է դատարկ լինել։
- Կանչի թիրախը պահվում է անունով. կապը semantic-ի արդյունք է։

### 7.8. `Return`

```cpp
class Return final : public Statement {
public:
    const Expression::Ptr _value;
};
```

- `_value`-ը երբեք `nullptr` չէ վավեր ծառում. մերկ `RETURN` չկա։
- `RETURN`-ի օրինականությունը (միայն ֆունկցիայում, ճիշտ տիպ) semantic-ի
  պարտականությունն է։

### 7.9. `Subroutine` և `Program`

```cpp
class Subroutine final : public Node {
public:
    const std::string _name;
    const std::vector<Parameter::Ptr> _parameters;
    const ScalarType::Ptr _returnType; // nullptr = պրոցեդուրա
    const Sequence::Ptr _body;
};

class Program final : public Node {
public:
    const std::vector<Subroutine::Ptr> _subroutines;
};
```

- `_returnType == nullptr`-ը պրոցեդուրա է. ոչ դատարկ `ScalarType`-ը՝
  ֆունկցիա։
- `Program`-ը կարող է պարունակել զրո ենթածրագիր (քերականորեն վավեր,
  semantic-ը կմերժի `Main`-ի բացակայությունը)։
- `Program::_subroutines`-ի հերթականությունը աղբյուրի հերթականությունն է։

## 8. Սեփականությունը և կյանքի տևողությունը

1. AST-ը **ՊԱՐՏԱՎՈՐ Է** լինի մեկ սեփականատիրոջով ծառ. ամեն
   `unique_ptr` պատկանում է իր ծնողին։
2. Հանգույցների sharing կամ ցիկլ **ՉՊԵՏՔ Է** լինի։
3. `Program`-ը սեփականատերն է բոլոր հանգույցների, ներառյալ տիպերի,
   արտահայտությունների և հրամանների։
4. `SymbolTable`-ը և `SemanticModel`-ը պահում են հում ցուցիչներ
   (`const Type*`) դեպի AST-ի տիպերը։ Դրանք **ՉՊԵՏՔ Է** ապրեն
   `Program`-ից ավելի երկար։
5. Parser-ից հետո AST-ը **ՉՊԵՏՔ Է** փոփոխվի. ոչ մի փուլ չի ավելացնում,
   հեռացնում կամ վերագրում հանգույց։
6. `NodeId`-ները կայուն են ծառի կյանքի ընթացքում և չեն վերօգտագործվում
   նույն գործընթացում։

## 9. Ինվարիանտներ

- `Program`-ը ոչ-`nullptr` է Parser-ի հաջող վերադարձից հետո։
- Ամեն `Expression::Ptr` և `Statement::Ptr` վավեր ծառում ոչ-`nullptr` է։
- `ScalarType`-ը միշտ ունի վավեր `Name`։
- `ArrayType`-ը միշտ ունի ոչ-`nullptr` `_base`։
- `ArrayType::_size`-ը `nullptr` է միայն բաց զանգվածի կամ Parser-ի
  վերականգնման դեպքում. վավեր ծրագրում բաց զանգվածը միայն պարամետր է։
- `Sequence::_items`-ը կարող է դատարկ լինել, բայց `Sequence`-ը ինքը
  ոչ-`nullptr` է։
- `If::_branches`-ը դատարկ չէ։
- `For::_step`-ը ոչ-`nullptr` է։
- Ծառը չի պարունակում ցիկլեր կամ կրկնվող սեփականություն։

## 10. Ճշտության չափանիշներ

### 10.1. Ֆունկցիոնալ

1. Բոլոր `NodeKind`-ները ներկայացված են համապատասխան դասերով։
2. Բոլոր դաշտերը կարող են կարդացվել առանց dynamic cast-ի՝ ըստ
   `kind`-ի ճիշտ դասի։
3. `NodeId`-ները եզակի են և աճող։
4. `line`-ը համապատասխանում է աղբյուրի տողին։
5. Տիպերի հավասարությունը ճիշտ է բաց/փակ զանգվածների համար՝ ըստ
   բաժին 5.5-ի։
6. Ծառի ոչնչացումը չի առաջացնում double-free կամ leak (unique_ptr
   սեփականություն)։

### 10.2. Թեստերի մատրից

| Դեպք | Ինչ է ստուգվում | Թեստ |
|---|---|---|
| Հանգույցի հիմք | `kind`, `line`, `id` | `ast_test.cxx` |
| Պարզ արտահայտություններ | `Boolean`, `Number`, `Text`, `Variable` | `ast_test.cxx` |
| Տիպեր | `ScalarType`, `ArrayType`, բաց զանգված | `ast_test.cxx` |
| Կազմական արտահայտություններ | `Unary`, `Binary`, `Apply` | `ast_test.cxx` |
| Հայտարարություններ | `Dim`/`Parameter` | `ast_test.cxx` |
| `LET` | պարզ և ինդեքսավորված | `ast_test.cxx` |
| Ղեկավարում | `If`, `While`, `For` | `ast_test.cxx` |
| Ծրագիր | `Call`, `Return`, `Subroutine`, `Program` | `ast_test.cxx` |
| Եզակի ID | երկու հանգույց տարբեր ID | պետք է ավելացվի |
| Տիպի հավասարություն | չափը չի ազդում | պետք է ավելացվի |
| Դատարկ `Sequence`/`Program` | թույլատրելիություն | պետք է ավելացվի |

### 10.3. Ընդունման ստուգում

```sh
ctest --test-dir build -R prunus.tests --output-on-failure
```

## 11. Ընթացիկ վիճակը և բացերը

Իրականացված է.

- բոլոր հանգույցները և դաշտերը,
- `NodeId`-ի միապաղաղ հաշվիչը,
- `Type`-ի հիերարխիան և հավասարությունը,
- `unique_ptr`-ով սեփականությունը,
- AST-ի unit թեստերը։

Սահմանափակումներ.

1. `NodeId`-ի հաշվիչը ատոմիկ չէ. զուգահեռ parse չի աջակցվում։
2. `Position`-ը միայն տող է (`uint32_t`), ոչ սյունակ կամ byte offset։
3. `Parameter`-ը `Dim`-ի alias է. դա պարզ է, բայց պարամետրի և լոկալի
   տարբերությունը պահվում է միայն `VariableSymbol::storage`-ում։
4. `Number`-ը պահում է `double`, ուստի շատ մեծ ամբողջ թվերը կարող են
   կորցնել ճշգրտությունը. լեզուն ամբողջ տիպ չունի, այնպես որ սա
   ընդունելի է, բայց պետք է հիշվի։
5. Ստատիկ `scalarType()`-ի տիպերը սպառում են `NodeId`-ներ՝ առանց
   աղբյուրի հանգույց լինելու։ Դա չի խախտում եզակիությունը, բայց
   ID-ները պետք է դիտարկել որպես անթափանց նույնականացուցիչներ։

## 12. Հղումներ

- [`99-syntax.md`](99-syntax.md) — ծառի ձևը
- [`04-parser-spec.md`](04-parser-spec.md) — ծառի կառուցումը
- [`06-semantic-spec.md`](06-semantic-spec.md) — արտաքին իմաստային մոդելը
- [`07-astlisp-spec.md`](07-astlisp-spec.md) — ծառի տեքստային ներկայացումը
- [`10-ircodegen-spec.md`](10-ircodegen-spec.md) — ծառի սպառումը backend-ում
