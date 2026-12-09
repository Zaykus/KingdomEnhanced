#include "arabic_shaper.h"
#include "i18n.h"
#include <unordered_map>
#include <string>
#include <cstdarg>
#include <cstdio>

static Lang g_currentLang = Lang::English;

struct Entry {
    const char* en;
    const char* zh;
    const char* ko;
    const char* es;
    const char* de;
    const char* fr;
    const char* ar;
};

static const std::unordered_map<std::string, Entry> kDict = {
    // Tabs
    { "TAB_PLAYER", { "[ PLAYER ]", "[ 君主 ]", "[ 군주 ]", "[ MONARCA ]", "[ SPIELER ]", "[ JOUEUR ]", "[ الحاكم ]" } },
    { "TAB_ECONOMY", { "[ ECONOMY ]", "[ 经济 ]", "[ 경제 ]", "[ ECONOMÍA ]", "[ WIRTSCHAFT ]", "[ ÉCONOMIE ]", "[ الاقتصاد ]" } },
    { "TAB_ARMY", { "[ ARMY ]", "[ 军队 ]", "[ 군대 ]", "[ EJÉRCITO ]", "[ ARMEE ]", "[ ARMÉE ]", "[ الجيش ]" } },
    { "TAB_KINGDOM", { "[ KINGDOM ]", "[ 王国 ]", "[ 왕국 ]", "[ REINO ]", "[ KÖNIGREICH ]", "[ ROYAUME ]", "[ المملكة ]" } },
    { "TAB_MAIN", { "[ MAIN ]", "[ 首页 ]", "[ 메인 ]", "[ PRINCIPAL ]", "[ HAUPT ]", "[ ACCUEIL ]", "[ الرئيسية ]" } },
    { "TAB_CHEATS", { "[ CHEATS ]", "[ 作弊 ]", "[ 치트 ]", "[ TRUCOS ]", "[ CHEATS ]", "[ TRICHE ]", "[ التعديلات والشفرات ]" } },
    { "TAB_SPAWNER", { "[ SPAWNER ]", "[ 生成器 ]", "[ 소환기 ]", "[ GENERADOR ]", "[ SPAWNER ]", "[ SPAWNER ]", "[ الاستدعاء ]" } },
    { "TAB_LAB", { "[ LAB ]", "[ 实验 ]", "[ 연구소 ]", "[ LAB ]", "[ LABOR ]", "[ LABO ]", "[ المختبر ]" } },
    { "TAB_HARD", { "[ HARD ]", "[ 困难 ]", "[ 하드 ]", "[ DIFÍCIL ]", "[ SCHWER ]", "[ DIFFICILE ]", "[ الوضع الصعب ]" } },
    { "TAB_MONITOR", { "[ MONITOR ]", "[ 监控 ]", "[ 모니터 ]", "[ MONITOR ]", "[ MONITOR ]", "[ STATS ]", "[ الرصد والمراقبة ]" } },
    { "TAB_SETTINGS", { "[ SETTINGS ]", "[ 设置 ]", "[ 설정 ]", "[ AJUSTES ]", "[ EINSTELLUNGEN ]", "[ PARAMÈTRES ]", "[ الإعدادات ]" } },
    { "TAB_LOGS", { "[ LOGS ]", "[ 日志 ]", "[ 로그 ]", "[ REGISTROS ]", "[ PROTOKOLL ]", "[ JOURNAUX ]", "[ السجلات ]" } },

    // Tab Headlines & Subtitles
    { "HL_TAB_PLAYER", { "MONARCH & PLAYER POWERS", "君主与玩家特权", "군주 및 플레이어 능력", "MONARCA Y PODERES", "MONARCH & SPIELERKRÄFTE", "MONARQUE ET POUVOIRS", "الحاكم وقدرات اللاعب" } },
    { "SUB_TAB_PLAYER", { "God mode, movement speed, quick teleportation, and divine weapons", "无敌状态、移动速度、快捷传送与神圣武器", "무적, 이동 속도, 빠른 순간이동 및 신성 무기", "Modo dios, velocidad, teletransporte rápido y armas divinas", "Gottmodus, Geschwindigkeit, Schnellreise und göttliche Waffen", "Mode dieu, vitesse, téléportation rapide et armes divines", "الحصانة، سرعة الحركة، التنقل السريع، والأسلحة الإلهية" } },
    { "HL_TAB_ECONOMY", { "ROYAL TREASURY & ECONOMY", "王冠金库与经济", "왕실 금고 및 경제", "TESORO REAL Y ECONOMÍA", "SCHATZKAMMER & WIRTSCHAFT", "TRÉSOR ROYAL ET ÉCONOMIE", "خزينة التاج والاقتصاد" } },
    { "SUB_TAB_ECONOMY", { "Coins, gems, bag capacity, farm output, and banker vault automation", "金币、宝石、钱包容量、农场产出与银行金库自动化", "동전, 보석, 주머니 용량, 농장 수확 및 은행 금고 자동화", "Monedas, gemas, bolsa, producción agrícola y bóveda bancaria", "Münzen, Edelsteine, Beutel, Farmertrag und Bank-Automatisierung", "Pièces, gemmes, bourse, récoltes et automatisation bancaire", "العملات، الجواهر، سعة الكيس، إنتاج المزارع، وأتمتة البنك" } },
    { "HL_TAB_ARMY", { "ARMY, UNITS & SIEGE", "军队、兵种与攻城重器", "군대, 병종 및 공성 무기", "EJÉRCITO, UNIDADES Y ASEDIO", "ARMEE, EINHEITEN & BELAGERUNG", "ARMÉE, UNITÉS ET SIÈGE", "الجيش والوحدات وأسلحة الحصار" } },
    { "SUB_TAB_ARMY", { "Combat actions, tool drops, squad rally, unit buffs, and siege engines", "战斗指令、工具投放、部队集结、兵种强化与攻城器械", "전투 명령, 도구 드롭, 부대 집결, 병종 버프 및 공성 병기", "Combate, herramientas, reagrupación, mejoras de tropas y asedio", "Kampfaktionen, Werkzeuge, Truppen-Buffs und Belagerungswaffen", "Combat, outils, ralliement, buffs d'unités et engins de siège", "أوامر القتال، إسقاط الأدوات، تقوية الوحدات، وأسلحة الحصار" } },
    { "HL_TAB_KINGDOM", { "KINGDOM, WORLD & BUILDERS", "王国建设、世界与工匠", "왕국, 월드 및 건설", "REINO, MUNDO Y CONSTRUCCIÓN", "KÖNIGREICH, WELT & BAU", "ROYAUME, MONDE ET CONSTRUCTION", "المملكة والعالم والبناء" } },
    { "SUB_TAB_KINGDOM", { "Time, weather, seasons, castle & tech unlocks, builders, forest, and wildlife", "时间、天气、季节、城堡科技、工匠建筑、森林与野生动物", "시간, 날씨, 계절, 성/테크 해금, 일꾼, 숲 및 야생동물", "Tiempo, clima, estaciones, tecnología, constructores, bosques y fauna", "Zeit, Wetter, Jahreszeiten, Technologie, Arbeiter, Wald & Tierwelt", "Temps, météo, saisons, technologies, bâtisseurs, forêt et faune", "الوقت والطقس والفصول، تقنيات المملكة، البناؤون، الغابات والحياة البرية" } },
    { "HL_TAB_MAIN", { "ROYAL ESSENTIALS", "皇家核心与基础", "왕실 기본 관리", "ESENCIALES REALES", "KÖNIGLICHE GRUNDLAGEN", "ESSENTIELS ROYAUX", "الأساسيات الملكية" } },
    { "SUB_TAB_MAIN", { "Crown treasury, monarch attributes, and core interface modules", "王冠金库、君主属性与核心界面模块", "왕실 금고, 군주 속성 및 핵심 인터페이스 모듈", "Tesoro real, atributos del monarca y módulos centrales", "Königliche Schatzkammer, Monarchen-Attribute und Kernmodule", "Trésor royal, attributs du monarque et modules principaux", "خزينة التاج، خصائص الحاكم، وعناصر الواجهة الأساسية" } },
    { "HL_TAB_CHEATS", { "ROYAL SOVEREIGNTY & CHEATS", "至高王权与作弊", "왕권 강화 및 치트", "SOBERANÍA REAL Y TRUCOS", "KÖNIGLICHE SOUVERÄNITÄT & CHEATS", "SOUVERAINETÉ ROYALE ET TRICHE", "السيادة الملكية والتعديلات" } },
    { "SUB_TAB_CHEATS", { "Invincible sovereignty, economy multipliers, and combat overrides", "无敌王权、经济倍率与战斗特权", "무적 통치, 경제 배율 및 전투 특권", "Soberanía invencible, multiplicadores de economía y combate", "Unbesiegbare Souveränität, Wirtschafts-Multiplikatoren und Kampf-Boni", "Souveraineté invincible, multiplicateurs économiques et combat", "حصانة تامة، مضاعفات اقتصادية، وصلاحيات القتال" } },
    { "HL_TAB_SPAWNER", { "IMPERIAL BARRACKS & SPAWNER", "帝国军营与生成器", "제국 병영 및 소환기", "CUARTEL IMPERIAL Y GENERADOR", "KAISERLICHE KASERNE & SPAWNER", "CASERNE IMPÉRIALE ET GÉNÉRATEUR", "الثكنات الإمبراطورية والاستدعاء" } },
    { "SUB_TAB_SPAWNER", { "Recruit loyal subjects, call upon hermits, or conjure greed adversaries", "招募忠诚臣民、召唤隐士或引来贪婪敌人", "충성스러운 백성 모집, 은둔자 소환 또는 그리드 적 생성", "Recluta súbditos, convoca ermitaños o genera enemigos", "Loyale Untertanen rekrutieren, Einsiedler rufen oder Greed beschwören", "Recrutez des sujets, invoquez des ermites ou des ennemis", "تجنيد الرعايا المخلصين، استدعاء النساك، أو استدعاء وحوش الطمع" } },
    { "HL_TAB_LAB", { "ROYAL ALCHEMY & KINGDOM LAB", "皇家炼金与王国实验室", "왕립 연금술 및 실험실", "ALQUIMIA REAL Y LABORATORIO", "KÖNIGLICHE ALCHEMIE & LABOR", "ALCHIMIE ROYALE ET LABORATOIRE", "الكيمياء الملكية ومختبر المملكة" } },
    { "SUB_TAB_LAB", { "Weather manipulations, civilization tech, and siege fortifications", "天气调控、文明科技与攻城防御工事", "날씨 조작, 문명 기술 및 공성 요새화", "Control del clima, tecnología y fortificaciones de asedio", "Wettermanipulation, Zivilisationstechnologie und Belagerungsanlagen", "Météo, technologies de civilisation et fortifications", "التحكم بالطقس، علوم الحضارة، والتحصينات الدفاعية" } },
    { "HL_TAB_HARD", { "CURSED REALM & HARD MODE", "诅咒国度与困难模式", "저주받은 왕국 및 하드 모드", "REINO MALDITO Y MODO DIFÍCIL", "VERFLUCHTES REICH & HARD MODE", "ROYAUME MAUDIT ET MODE DIFFICILE", "المملكة الملعونة والوضع الصعب" } },
    { "SUB_TAB_HARD", { "Enemy wave multipliers, director threats, and custom challenge rules", "敌军波次倍率、导演威胁与自定义挑战规则", "적 웨이브 배율, 위협 지수 및 맞춤 챌린지 규칙", "Multiplicadores de oleadas, amenazas del director y reglas de desafío", "Wellen-Multiplikatoren, Bedrohungen und Herausforderungen", "Multiplicateurs de vagues, menaces et défis personnalisés", "مضاعفات موجات الأعداء، تهديدات الموجه، وتحديات مخصصة" } },
    { "HL_TAB_MONITOR", { "REALM INTELLIGENCE & RADAR", "王国情报与全景雷达", "왕국 정보 및 전술 레이더", "INTELIGENCIA DEL REINO Y RADAR", "KÖNIGREICHS-AUFKLÄRUNG & RADAR", "RENSEIGNEMENTS DU ROYAUME ET RADAR", "استخبارات المملكة والرادار" } },
    { "SUB_TAB_MONITOR", { "Live tactical telemetry of kingdom assets, portals, and entities", "王国资产、传送门与实体的实时战术遥测", "왕국 자산, 포털 및 주요 개체 실시간 전술 원격 측정", "Telemetría táctica en vivo de activos, portales y entidades", "Live-Telemetrie von Gebäuden, Portalen und Einheiten", "Télémétrie tactique en direct des bâtiments, portails et entités", "بيانات تكتيكية مباشرة عن منشآت المملكة وبواباتها ووحداتها" } },
    { "HL_TAB_SETTINGS", { "REALM DECREES & CONFIGURATION", "王国法令与个性化配置", "왕국 조례 및 환경 설정", "DECRETOS REALES Y CONFIGURACIÓN", "KÖNIGLICHE DEKRETE & KONFIGURATION", "DÉCRETS ROYAUX ET CONFIGURATION", "المراسيم الملكية والإعدادات" } },
    { "SUB_TAB_SETTINGS", { "Interface scaling, localization, and persistent profile storage", "界面缩放、多国语言与配置持久化保存", "인터페이스 배율, 언어 현지화 및 프로필 영구 저장", "Escalado de interfaz, localización y almacenamiento de perfiles", "UI-Skalierung, Lokalisierung und Profilspeicherung", "Échelle de l'interface, localisation et profils", "تحجيم الواجهة، اللغات، وحفظ الملفات الشخصية" } },
    { "HL_TAB_LOGS", { "CHRONICLES & AUDIT LOGS", "王国编年史与系统日志", "연대기 및 진단 로그", "CRÓNICAS Y REGISTROS", "CHRONIKEN & PROTOKOLLE", "CHRONIQUES ET JOURNAUX", "السجلات والوقائع الملكية" } },
    { "SUB_TAB_LOGS", { "Real-time system events, actions, and game runtime diagnostic telemetry", "实时系统事件、用户操作与游戏运行时诊断记录", "실시간 시스템 이벤트, 작업 기록 및 런타임 진단 로그", "Eventos del sistema en tiempo real y diagnósticos de ejecución", "Echtzeit-Ereignisse, Aktionen und Laufzeit-Diagnosen", "Événements système en temps réel, actions et diagnostics", "أحداث النظام المباشرة، الإجراءات، والتشخيصات البرمجية" } },

    // Sections & Titles
    { "MENU_TITLE", { "KINGDOM ENHANCED", "王国增强", "킹덤 인핸스드", "REINO MEJORADO", "KINGDOM ENHANCED", "ROYAUME AMÉLIORÉ", "KINGDOM ENHANCED" } },
    { "SEC_ESSENTIALS", { "QUICK ESSENTIALS", "快捷核心", "빠른 기본 기능", "ESENCIALES RÁPIDOS", "SCHNELLE FUNKTIONEN", "ESSENTIELS RAPIDES", "إجراءات سريعة" } },
    { "SEC_HOTKEYS", { "ACTIVE HOTKEYS", "生效快捷键", "활성 단축키", "ATAJOS ACTIVOS", "TASTATURKÜRZEL", "RACCOURCIS ACTIFS", "المفاتيح السريعة النشطة" } },
    { "SEC_INVINCIBLE", { "SURVIVAL & COOLDOWNS", "生存与冷却", "생존 및 쿨다운", "SUPERVIVENCIA Y ENFRIAMIENTOS", "ÜBERLEBEN & ABKLINGZEITEN", "SURVIE ET RECHARGEMENTS", "الحصانة ووقت الانتظار" } },
    { "SEC_MOVEMENT", { "MOVEMENT & SCALING", "移动与缩放", "이동 및 크기", "MOVIMIENTO Y ESCALA", "BEWEGUNG & SKALIERUNG", "DÉPLACEMENT & ÉCHELLE", "الحركة والتحجيم" } },
    { "SEC_ARTEMIS", { "ARTEMIS BOW", "阿尔忒弥斯之弓", "아르테미스의 활", "ARCO DE ARTEMISA", "ARTEMIS-BOGEN", "ARC D'ARTÉMIS", "قوس أرتميس" } },
    { "SEC_DIVINE_WEAPONS", { "DIVINE ARTIFACTS & SPECIAL WEAPONS", "神圣神兵与特殊神器", "신성 무기 및 전설 유물", "ARMAS DIVINAS Y ARTEFACTOS", "GÖTTLICHE WAFFEN & ARTEFAKTE", "ARMES DIVINES ET ARTEFACTS", "الأسلحة الإلهية والآثار الخاصة" } },
    { "TXT_WEAPONS_HINT", { "Equip legendary god-weapons directly into monarch's hands:", "直接将传奇神圣神器装备至君主手中：", "군주의 손에 전설의 신성 무기를 직접 장착합니다:", "Equipa armas divinas directamente en las manos del monarca:", "Rüste legendäre Götterwaffen direkt in die Hände des Monarchen aus:", "Équipez des armes divines directement dans les mains du monarque :", "تجهيز الأسلحة الأسطورية مباشرة في يد الحاكم:" } },
    { "WEAPON_ARTEMIS", { "Bow of Artemis", "阿尔忒弥斯之弓", "아르테미스의 활", "Arco de Artemisa", "Bogen der Artemis", "Arc d'Artémis", "قوس أرتميس" } },
    { "WEAPON_HEPHAESTUS", { "Hephaestus Hammer", "赫菲斯托斯之锤", "헤파이토스의 망치", "Martillo de Hefesto", "Hephaistos' Hammer", "Marteau d'Héphaïstos", "مطرقة هيفايستوس" } },
    { "WEAPON_MEDUSA", { "Medusa's Aegis", "美杜莎之盾", "메두사의 방패", "Égida de Medusa", "Medusas Schild", "Égide de Méduse", "درع ميدوسا" } },
    { "WEAPON_HERMES", { "Staff of Hermes", "赫尔墨斯之杖", "헤르메스의 지팡이", "Vara de Hermes", "Hermesstab", "Caducée d'Hermès", "عصا هرمس" } },
    { "WEAPON_THOR", { "Thor's Mjolnir", "雷神之锤 (妙尔尼尔)", "토르의 묠니르", "Mjolnir de Thor", "Thors Hammer", "Mjölnir de Thor", "مطرقة ثور (ميولنير)" } },
    { "WEAPON_HEL", { "Scythe of Hel", "海拉之镰", "헬의 낫", "Guadaña de Hel", "Sense von Hel", "Faux de Hel", "منجل هيل" } },
    { "WEAPON_HEIMDALL", { "Heimdall's Horn", "海姆达尔号角", "헤임달의 나팔", "Cuerno de Heimdall", "Heimdalls Horn", "Cor d'Heimdall", "بوق هايمدال" } },
    { "WEAPON_LOKI", { "Staff of Loki", "洛基之杖", "로키의 지팡이", "Báculo de Loki", "Lokis Stab", "Bâton de Loki", "عصا لوكي" } },
    { "WEAPON_RA", { "Staff of Ra", "拉神之杖", "라의 지팡이", "Báculo de Ra", "Stab des Ra", "Bâton de Râ", "صولجان رع" } },
    { "WEAPON_BOOK_DEAD", { "Book of the Dead", "亡灵之书", "사자의 서", "Libro de los Muertos", "Totenbuch", "Livre des Morts", "كتاب الموتى" } },
    { "WEAPON_ANUBIS", { "Flail of Anubis", "阿努比斯连枷", "아누비스의 도리깨", "Mayal de Anubis", "Geißel des Anubis", "Fléau d'Anubis", "سوط أنوبيس" } },
    { "WEAPON_KHONSU", { "Scepter of Khonsu", "孔苏权杖", "콘수의 홀", "Cetro de Khonsu", "Zepter des Chons", "Sceptre de Khonsou", "صولجان خونسو" } },
    { "WEAPON_UNEQUIP", { "None (Unequip)", "无 (卸下武器)", "없음 (무기 해제)", "Ninguno (Desequipar)", "Keine (Ablegen)", "Aucune (Désarmer)", "بدون (إلغاء التجهيز)" } },
    { "BTN_TRIGGER_SPECIAL_WEAPON", { "[ TRIGGER SPECIAL ABILITY (Hotkey: F) ]", "[ 触发神器特技 (快捷键: F) ]", "[ 특수 능력 발동 (단축키: F) ]", "[ ACTIVAR HABILIDAD ESPECIAL (Atajo: F) ]", "[ SPEZIALFÄHIGKEIT AUSLÖSEN (Taste: F) ]", "[ DÉCLENCHER CAPACITÉ SPÉCIALE (Raccourci: F) ]", "[ تفعيل القدرة الخاصة (مفتاح: F) ]" } },
    { "SEC_ECONOMY", { "ECONOMY", "经济与货币", "경제", "ECONOMÍA", "WIRTSCHAFT", "ÉCONOMIE", "الاقتصاد والعملة" } },
    { "SEC_MILITARY", { "MILITARY", "军事与战斗", "군사", "MILITAR", "MILITÄR", "MILITAIRE", "الجيش والقتال" } },
    { "SEC_BUILDERS", { "CONSTRUCTION & BUILDERS", "建筑与工匠", "건설 및 일꾼", "CONSTRUCCIÓN Y CONSTRUCTORES", "BAU & ARBEITER", "CONSTRUCTION & BÂTISSEURS", "البناء والعمال" } },
    { "SEC_SPAWN_PARAMS", { "SPAWNER SETTINGS & TARGET LOCATION", "生成设置与目标位置", "소환 설정 및 대상 위치", "AJUSTES DE GENERACIÓN Y DESTINO", "SPAWNER-EINSTELLUNGEN & ZIELORT", "PARAMÈTRES DU GÉNÉRATEUR ET EMPLACEMENT", "إعدادات الاستدعاء وموقع الهدف" } },
    { "SEC_SPAWN_CIT", { "SPAWN CITIZENS & ROLES", "生成平民与职业", "시민 및 직업 소환", "GENERAR CIUDADANOS", "BÜRGER SPAWNEN", "GÉNÉRER DES CITOYENS", "استدعاء المواطنين والمهن" } },
    { "SEC_SPAWN_HERM", { "SPAWN HERMITS", "生成隐士", "은둔자 소환", "GENERAR HERMITAÑOS", "EINSIEDLER SPAWNEN", "GÉNÉRER DES ERMITES", "استدعاء النساك" } },
    { "SEC_SPAWN_ANIMALS", { "SPAWN WILD ANIMALS", "生成野生动物", "야생 동물 소환", "GENERAR ANIMALES SALVAJES", "WILDE TIERE SPAWNEN", "GÉNÉRER DES ANIMAUX SAUVAGES", "استدعاء الحيوانات البرية" } },
    { "SEC_SPAWN_MOUNTS", { "SPAWN MOUNTS & STEEDS", "生成坐骑与神兽", "탈것 및 신수 소환", "GENERAR MONTURAS", "REITTIERE SPAWNEN", "GÉNÉRER DES MONTURES", "استدعاء الخيول والممتطيات" } },
    { "SEC_SPAWN_GREED", { "SPAWN GREED ENEMIES", "生成贪婪敌人", "그리드 적 소환", "GENERAR ENEMIGOS GREED", "GREED-FEINDE SPAWNEN", "GÉNÉRER DES ENNEMIS GREED", "استدعاء وحوش الطمع" } },
    { "SEC_TIME_SEASON", { "TIME, WEATHER & SEASONS", "时间、天气与季节", "시간, 날씨 및 계절", "TIEMPO, CLIMA Y ESTACIONES", "ZEIT, WETTER & JAHRESZEITEN", "TEMPS, MÉTÉO ET SAISONS", "الوقت والطقس والفصول" } },
    { "SEC_TECH_KINGDOM", { "KINGDOM & TECHNOLOGY", "王国建设与科技", "왕국 및 테크", "REINO Y TECNOLOGÍA", "KÖNIGREICH & TECHNOLOGIE", "ROYAUME & TECHNOLOGIE", "المملكة والتكنولوجيا" } },
    { "SEC_WORLD_BUFF", { "UNIT BUFFS & ARCHERY", "兵种增益与弓箭", "유닛 버프 및 궁술", "MEJORAS DE UNIDADES Y ARQUERÍA", "EINHEITEN-BUFFS & BOGENSCHIESSEN", "BUFFS D'UNITÉS ET ARCHERIE", "تقوية الوحدات والرماية" } },
    { "SEC_DROP_TOOLS", { "DROP TOOLS & WEAPONS", "投放工具与武器", "도구 및 무기 드롭", "SOLTAR HERRAMIENTAS Y ARMAS", "WERKZEUGE & WAFFEN ABWERFEN", "LÂCHER OUTILS ET ARMES", "إسقاط الأدوات والأسلحة" } },
    { "SEC_POP_WILDLIFE", { "POPULATION & WILDLIFE", "人口与野生动物", "인구 및 야생동물", "POBLACIÓN Y FAUNA", "BEVÖLKERUNG & TIERWELT", "POPULATION ET FAUNE", "السكان والحياة البرية" } },
    { "SEC_SIEGE_WEAPONS", { "SIEGE WEAPONRY (BALLISTA & CATAPULT)", "攻城重器 (弩炮与投石车)", "공성 무기 (발리스타 & 투석기)", "ARMAS DE ASEDIO (BALLESTA Y CATAPULTA)", "BELAGERUNGSWAFFEN", "ARMES DE SIÈGE (BALISTE ET CATAPULTE)", "أسلحة الحصار (المنجنيق والعرادة)" } },
    { "SEC_SIEGE", { "SIEGE & RULER BUFFS", "攻城与君主增益", "공성 및 군주 버프", "ASEDIO Y MEJORAS DE GOBERNANTE", "BELAGERUNG & HERRSCHER", "SIÈGE & BUFFS DU SOUVERAIN", "الحصار وتعزيزات الحاكم" } },
    { "SEC_WAVE_SCALING", { "WAVE SCALING & PORTALS", "波次倍率与传送门", "웨이브 배율 및 포털", "ESCALADO DE OLEADAS Y PORTALES", "WELLEN-SKALIERUNG & PORTALE", "ÉCHELLE DES VAGUES & PORTAILS", "مقياس الموجات والبوابات" } },
    { "SEC_DIFFICULTY", { "DIFFICULTY MULTIPLIERS", "难度与系数调整", "난이도 배율", "MULTIPLICADORES DE DIFICULTAD", "SCHWIERIGKEITS-MULTIPLIKATOREN", "MULTIPLICATEURS DE DIFFICULTÉ", "مضاعفات الصعوبة" } },
    { "SEC_RULES", { "RULES & RESTRICTIONS", "规则与限制", "규칙 및 제한", "REGLAS Y RESTRICCIONES", "REGELN & BESCHRÄNKUNGEN", "RÈGLES & RESTRICTIONS", "القواعد والقيود" } },
    { "SEC_LANGUAGE", { "LANGUAGE", "语言选择", "언어 선택", "IDIOMA", "SPRACHE", "LANGUE", "اللغة" } },
    { "SEC_MODULES", { "MODULE TOGGLES", "模块开关", "모듈 토글", "MÓDULOS", "MODULE", "MODULES", "خيارات الواجهة" } },
    { "SEC_DISPLAY", { "DISPLAY / 4K SCALING", "显示与4K缩放", "화면 및 4K 배율", "PANTALLA / ESCALADO 4K", "ANZEIGE / 4K-SKALIERUNG", "AFFICHAGE / ÉCHELLE 4K", "العرض وتحجيم 4K" } },
    { "SEC_SAVE_LOAD", { "SAVE / LOAD", "保存与载入", "저장 / 불러오기", "GUARDAR / CARGAR", "SPEICHERN / LADEN", "SAUVEGARDER / CHARGER", "الحفظ والتحميل" } },

    // Buttons
    { "BTN_DROP_10_C", { "+10 Coins", "+10 金币", "+10 코인", "+10 Monedas", "+10 Münzen", "+10 Pièces", "+10 عملات" } },
    { "BTN_DROP_50_C", { "+50 Coins", "+50 金币", "+50 코인", "+50 Monedas", "+50 Münzen", "+50 Pièces", "+50 عملة" } },
    { "BTN_ADD_5_GEMS", { "+5 Gems", "+5 宝石", "+5 보석", "+5 Gemas", "+5 Edelsteine", "+5 Gemmes", "+5 جواهر" } },
    { "BTN_FILL_WALLET", { "Fill Wallet", "装满钱包", "지갑 채우기", "Llenar Monedero", "Börse Füllen", "Remplir Bourse", "ملء محفظة العملات" } },
    { "BTN_CLEAR_COINS", { "Clear Coins", "清空硬币", "코인 비우기", "Vaciar Monedas", "Münzen Leeren", "Vider Pièces", "تفريغ العملات فقط" } },
    { "BTN_LAUNCH_BOULDER", { "Launch Boulder (Space)", "发射投石车巨石 (空格)", "바위 발사 (스페이스바)", "Lanzar Roca", "Felsbrocken Schleudern", "Lancer Rocher", "إطلاق صخرة (مفتاح المسافة)" } },
    { "BTN_KILL_ENEMIES", { "Kill All Enemies", "消灭所有敌人", "모든 적 처치", "Eliminar Enemigos", "Alle Feinde Töten", "Tuer Tous les Ennemis", "القضاء على جميع الأعداء" } },
    { "BTN_DESTROY_PORTALS", { "Destroy Portals", "摧毁所有传送门", "모든 포털 파괴", "Destruir Portales", "Portale Zerstören", "Détruire Portails", "تدمير جميع البوابات" } },
    { "BTN_RECRUIT_VAGRANTS", { "Recruit Vagrants", "招募所有乞丐", "모든 방랑자 고용", "Reclutar Vagabundos", "Vagabunden Anwerben", "Recruter Vagabonds", "تجنيد جميع المتشردين" } },
    { "BTN_MAX_ARMY", { "Max Army", "军队最大化", "최대 군대 편성", "Ejército al Máximo", "Maximale Armee", "Armée Maximale", "ترقية الجيش للحد الأقصى" } },
    { "BTN_DROP_BOW", { "Drop Bow", "掉落弓箭", "활 버리기", "Soltar Arco", "Bogen Fallenlassen", "Lâcher Arc", "إسقاط قوس" } },
    { "BTN_DROP_HAMMER", { "Drop Hammer", "掉落锤子", "망치 버리기", "Soltar Martillo", "Hammer Fallenlassen", "Lâcher Marteau", "إسقاط مطرقة" } },
    { "BTN_DROP_SHIELD", { "Drop Round Shield", "掉落圆盾", "원형 방패 버리기", "Soltar Escudo Redondo", "Rundschild Fallenlassen", "Lâcher Bouclier Rond", "إسقاط درع مستدير" } },
    { "BTN_SAVE_CONFIG", { "Save Configuration", "保存模组配置", "설정 저장", "Guardar Ajustes", "Einstellungen Speichern", "Enregistrer Config", "حفظ الإعدادات" } },
    { "LBL_PRESETS", { "Quick Presets:", "快速预设：", "빠른 프리셋:", "Preajustes:", "Voreinstellungen:", "Préréglages :", "الإعدادات المسبقة:" } },
    { "BTN_PRESET_QOL", { "QoL Only", "仅便捷增强", "편의 기능만", "Solo QoL", "Nur QoL", "QoL Uniquement", "تحسينات فقط" } },
    { "BTN_PRESET_SANDBOX", { "Sandbox", "沙盒无敌", "샌드박스", "Sandbox", "Sandbox", "Bac à sable", "وضع مفتوح" } },
    { "BTN_PRESET_HARDCORE", { "Hardcore", "硬核挑战", "하드코어", "Hardcore", "Hardcore", "Hardcore", "تحدي صعب" } },
    { "LBL_CUSTOM_SLOTS", { "Custom Profile Slots:", "自定义配置槽位：", "사용자 슬롯:", "Ranuras Personalizadas:", "Eigene Profil-Slots:", "Emplacements Perso :", "حفظ في خانات مخصصة:" } },
    { "BTN_SAVE_SLOT1", { "Save Slot 1", "保存到槽位 1", "슬롯 1 저장", "Guardar Ranura 1", "Slot 1 Speichern", "Sauver Slot 1", "حفظ خانة 1" } },
    { "BTN_LOAD_SLOT1", { "Load Slot 1", "读取槽位 1", "슬롯 1 불러오기", "Cargar Ranura 1", "Slot 1 Laden", "Charger Slot 1", "تحميل خانة 1" } },
    { "BTN_SAVE_SLOT2", { "Save Slot 2", "保存到槽位 2", "슬롯 2 저장", "Guardar Ranura 2", "Slot 2 Speichern", "Sauver Slot 2", "حفظ خانة 2" } },
    { "BTN_LOAD_SLOT2", { "Load Slot 2", "读取槽位 2", "슬롯 2 불러오기", "Cargar Ranura 2", "Slot 2 Laden", "Charger Slot 2", "تحميل خانة 2" } },
    { "TIP_SLOT_EMPTY", { "Slot is empty — save a profile first", "此槽位为空 — 请先保存配置", "슬롯이 비어 있습니다 — 먼저 저장하세요", "Ranura vacía — guarda primero", "Slot ist leer — zuerst speichern", "Emplacement vide — sauvegardez d'abord", "الخانة فارغة — احفظ إعداداً أولاً" } },
    { "BTN_LOAD_CONFIG", { "Reload Config", "重新加载配置", "설정 불러오기", "Recargar Ajustes", "Einstellungen Laden", "Recharger Config", "إعادة تحميل الإعدادات" } },
    { "BTN_UPGRADE_CASTLE", { "Instant Castle Upgrade", "城堡立即升级", "성 즉시 업그레이드", "Mejora Inmediata de Castillo", "Sofortiges Schloss-Upgrade", "Amélioration Immédiate du Château", "ترقية القلعة للحد الأقصى" } },
    { "CHK_UNLOCK_STONE", { "Unlock Stone Tech", "解锁石器科技", "석기 테크 잠금 해제", "Desbloquear Tecnología de Piedra", "Stein-Technologie Freischalten", "Débloquer Technologie de Pierre", "فتح تقنية العصر الحجري" } },
    { "CHK_UNLOCK_IRON", { "Unlock Iron / Metal Tech", "解锁铁器/金属科技", "철기/금속 테크 잠금 해제", "Desbloquear Tecnología de Hierro/Metal", "Eisen/Metall-Technologie Freischalten", "Débloquer Technologie de Fer/Métal", "فتح تقنية العصر الحديدي" } },

    // Checkboxes & Sliders
    { "CHK_GOD_MODE", { "Invincible King", "无敌国王", "무적 국왕", "Rey Invencible", "Unbesiegbarer König", "Roi Invincible", "وضع الخلود (مناعة الحاكم)" } },
    { "CHK_INVINCIBLE_ARMY", { "Invincible Army", "军队全员无敌", "무적 군대", "Ejército Invencible", "Unbesiegbare Armee", "Armée Invincible", "جيش لا يقهر (مناعة الجنود)" } },
    { "CHK_INF_STAMINA", { "Infinite Stamina", "无限体力", "무한 스태미나", "Estamina Infinita", "Unendliche Ausdauer", "Endurance Infinie", "طاقة ركض لا نهائية" } },
    { "CHK_MOUNT_NO_CD", { "Mount Ability No Cooldown", "坐骑技能无冷却", "탈것 능력 쿨다운 제거", "Sin Recarga de Montura", "Reittier ohne Abklingzeit", "Monture Sans Recharge", "قدرات الحصان بدون انتظار" } },
    { "CHK_ONE_COIN_EVERYTHING", { "1 Coin Everything", "万物1金币", "모든 비용 1코인", "Todo por 1 Moneda", "Alles für 1 Münze", "Tout à 1 Pièce", "كل شيء بعملة واحدة" } },
    { "CHK_NO_TOOL_CD", { "No Tool Cooldowns", "工具无冷却", "도구 쿨다운 제거", "Sin Recarga de Herramientas", "Keine Werkzeug-Abklingzeit", "Sans Temps de Recharge", "إلغاء فترة انتظار الأدوات" } },
    { "SLD_TRAVEL_SPEED", { "Speed Multiplier", "移动速度倍率", "이동 속도 배율", "Multiplicador de Velocidad", "Geschwindigkeits-Multiplikator", "Multiplicateur de Vitesse", "مضاعف سرعة الحركة" } },
    { "SLD_GAME_SPEED", { "Global Game Speed", "全局游戏速度", "전역 게임 속도", "Velocidad Global", "Globale Spielgeschwindigkeit", "Vitesse Globale", "سرعة اللعبة العامة" } },
    { "SLD_PLAYER_SCALE", { "Player Scale", "君主缩放大小", "군주 크기 조절", "Tamaño del Jugador", "Spielergröße", "Taille du Joueur", "حجم الحاكم" } },
    { "SLD_COIN_INCOME", { "Coin Income Multiplier", "金币收入倍率", "코인 획득 배율", "Multiplicador de Monedas", "Münzeinkommen-Multiplikator", "Multiplicateur de Pièces", "مضاعف دخل العملات" } },
    { "CHK_INSTANT_BUILD", { "Instant Build", "瞬间建造", "즉시 건설", "Construcción Instantánea", "Sofortbau", "Construction Instantanée", "بناء فوري للمنشآت" } },
    { "CHK_LARGE_CAMPS", { "Larger Beggar Camps", "大型乞丐营地", "대형 방랑자 캠프", "Campamentos Más Grandes", "Größere Vagabundenlager", "Grands Camps de Vagabonds", "مخيمات متشردين أكبر" } },
    { "SLD_CAMP_SPAWN_RATE", { "Camp Spawn Rate", "游民营地刷新倍率", "난민 캠프 생성 속도", "Tasa de Aparición en Campamentos", "Lager-Spawnrate", "Taux d'Apparition du Camp", "معدل ظهور المتشردين" } },
    { "SLD_BUILDER_SPEED", { "Builder Move Speed", "工匠移动速度", "일꾼 이동 속도", "Velocidad de Movimiento", "Baumeister-Lauftempo", "Vitesse de Déplacement", "سرعة تحرك عمال البناء" } },
    { "SLD_BUILDER_EFF", { "Build Speed", "建造速度", "건설 속도", "Velocidad de Construcción", "Baugeschwindigkeit", "Vitesse de Construction", "كفاءة سرعة البناء" } },
    { "CHK_MINIMAP", { "Top Minimap (M)", "顶部小地图 (M键)", "상단 미니맵 (M)", "Minimapa Superior (M)", "Obere Minikarte (M)", "Mini-carte Supérieure (M)", "الخريطة المصغرة العلوية (M)" } },
    { "CHK_STAMINA_BAR", { "Mount Stamina Bar", "坐骑耐力槽", "탈것 스태미나 바", "Barra de Estamina", "Ausdauerleiste", "Barre d'Endurance", "شريط طاقة الحصان" } },
    { "CHK_HOTKEYS", { "Enable Hotkeys", "启用快捷键", "단축키 활성화", "Habilitar Atajos", "Tastaturkürzel Aktivieren", "Activer Raccourcis", "تفعيل المفاتيح السريعة" } },
    { "CHK_BOLD_FONT", { "Bold Text Font", "加粗界面字体", "굵은 글꼴", "Fuente Negrita", "Fette Schrift", "Police Grasse", "استخدام خط عريض" } },
    { "CHK_NOTIFICATIONS", { "Action Toast Notifications", "屏幕操作提示", "화면 작업 알림 토스트", "Notificaciones Emergentes", "Aktions-Benachrichtigungen", "Notifications d'Action", "إظهار إشعارات العمليات المباشرة" } },
    { "CHK_PERSIST_SETTINGS", { "Save Mod Options Across Campaigns", "跨战役/DLC保留模组选项", "캠페인/DLC 간 모드 옵션 유지", "Guardar opciones del mod entre campañas", "Mod-Optionen über Kampagnen hinweg speichern", "Conserver options du mod entre les campagnes", "حفظ الخيارات عبر الحملات والجزر" } },
    { "SLD_UI_SCALE", { "UI Scale", "界面缩放", "UI 크기", "Escala de Interfaz", "UI-Skalierung", "Échelle de l'UI", "حجم الخط والواجهة" } },
    { "SLD_FONT_SCALE", { "Font Scale", "字体缩放", "글꼴 크기", "Escala de Fuente", "Schrift-Skalierung", "Échelle de la Police", "حجم الخط العام" } },
    { "BTN_CLEAR_BAG", { "Clear Wallet / Bag", "清空钱包与钱袋", "지갑 / 돈자루 비우기", "Vaciar Cartera / Bolsa", "Geldbeutel Leeren", "Vider la Bourse", "تفريغ الحقيبة / المحفظة" } },
    { "CHK_BIG_BAG", { "Big Bag (Expand Capacity)", "扩展大钱袋", "대형 돈자루 확장", "Bolsa Expandida", "Großer Geldbeutel", "Grande Bourse", "محفظة كبيرة (توسيع السعة)" } },
    { "LBL_BAG_CAPACITY", { "Bag Capacity", "钱袋容量", "지갑 용량", "Capacidad de Bolsa", "Beutelkapazität", "Capacité de la Bourse", "سعة المحفظة" } },

    // Units
    { "UNIT_PEASANT", { "Villager (Peasant)", "村民 (平民)", "주민 (농민)", "Aldeano (Campesino)", "Dorfbewohner (Bauer)", "Villageois (Paysan)", "قروي (مواطن حر)" } },
    { "UNIT_BEGGAR", { "Vagrant (Beggar)", "流民 (乞丐)", "방랑자 (거지)", "Vagabundo", "Vagabund", "Vagabond", "متشرد (مخيم)" } },
    { "UNIT_ARCHER", { "Archer", "弓箭手", "궁수", "Arquero", "Bogenschütze", "Archer", "رامي سهام" } },
    { "UNIT_BUILDER", { "Builder", "工匠", "일꾼", "Constructor", "Baumeister", "Bâtisseur", "عامل بناء" } },
    { "UNIT_FARMER", { "Farmer", "农夫", "농부", "Granjero", "Bauer", "Fermier", "مزارع" } },
    { "UNIT_PIKEMAN", { "Pikeman", "长矛兵", "창병", "Piquero", "Pikenier", "Piquier", "حامل رمح" } },
    { "UNIT_KNIGHT", { "Knight", "骑士", "기사", "Caballero", "Ritter", "Chevalier", "فارس" } },
    { "UNIT_NORSE", { "Berserker (Norse)", "狂战士 (北欧)", "광전사 (노르스)", "Berserker (Nórdico)", "Berserker (Nordisch)", "Berserker (Nordique)", "محارب هائج (نورسي)" } },
    { "UNIT_SHOGUN", { "Ninja (Shogun)", "忍者 (幕府)", "닌자 (쇼군)", "Ninja (Shogun)", "Ninja (Shogun)", "Ninja (Shogun)", "نينجا (شوغون)" } },
    { "UNIT_JAVELIN", { "Javelin Thrower", "标枪手 (法老)", "투창병 (파라오)", "Lanzador de Jabalina", "Speerwerfer", "Lanceur de Javelot", "رامي الرمح (الفراعنة)" } },
    { "UNIT_NINJA", { "Ninja", "忍者", "닌자", "Ninja", "Ninja", "Ninja", "نينجا" } },
    { "UNIT_BERSERKER", { "Berserker", "狂战士", "광전사", "Berserker", "Berserker", "Berserker", "محارب هائج" } },
    { "UNIT_SQUIRE", { "Squire", "侍从/护卫", "종자", "Escudero", "Knappe", "Écuyer", "مرافق فارس (درع)" } },

    // Hermits
    { "HERMIT_BAKER", { "Bakery Hermit", "面包隐士", "제빵사 은둔자", "Ermitaño Panadero", "Bäcker-Einsiedler", "Ermite Boulanger", "ناسك المخبز" } },
    { "HERMIT_BALLISTA", { "Ballista Hermit", "弩车隐士", "발리스타 은둔자", "Ermitaño Ballesta", "Ballisten-Einsiedler", "Ermite Baliste", "ناسك العرادة" } },
    { "HERMIT_STABLE", { "Stable Hermit", "马厩隐士", "마구간 은둔자", "Ermitaño Establo", "Stall-Einsiedler", "Ermite Écurie", "ناسك الإسطبل" } },
    { "HERMIT_HORN", { "Horn Hermit", "号角隐士", "나팔 은둔자", "Ermitaño Cuerno", "Horn-Einsiedler", "Ermite Cor", "ناسك البوق" } },
    { "HERMIT_FIRE", { "Fire Hermit", "烈火隐士", "불 은둔자", "Ermitaño Fuego", "Feuer-Einsiedler", "Ermite Feu", "ناسك النار" } },
    { "HERMIT_WARRIOR", { "Warrior Hermit", "战士隐士", "전사 은둔자", "Ermitaño Guerrero", "Krieger-Einsiedler", "Ermite Guerrier", "ناسك المحاربين" } },
    { "HERMIT_PERSEPHONE", { "Persephone Hermit", "冥后隐士", "페르세포네 은둔자", "Ermitaño Perséfone", "Persephone-Einsiedler", "Ermite Perséphone", "ناسك بيرسيفوني" } },
    { "HERMIT_DEMOLISHER", { "Demolisher Hermit", "爆破隐士", "파괴자 은둔자", "Ermitaño Demoledor", "Zerstörer-Einsiedler", "Ermite Démolisseur", "ناسك الهدم" } },

    // Greed
    { "GREED_GREEDLING", { "Greedling", "贪婪幼体", "그리들링", "Greedling", "Greedling", "Greedling", "وحش طمع صغير" } },
    { "GREED_FLYER", { "Flyer (Squid)", "飞行怪 (鱿鱼)", "비행체 (오징어)", "Volador", "Flieger", "Volant", "وحش طائر (سارق الرعايا)" } },
    { "GREED_STEALER", { "Crown Stealer", "王冠偷盗者", "왕관 탈취자", "Ladrón de Coronas", "Kronenräuber", "Voleur de Couronne", "سارق التيجان السريع" } },
    { "GREED_BREEDER", { "Breeder (Boss)", "母体巨兽 (Boss)", "브리더 (보스)", "Engendrador", "Züchter", "Géniteur", "وحش طمع عملاق" } },
    { "GREED_CRUSHER", { "Crusher", "碾压怪", "크러셔", "Aplastador", "Zermalmer", "Concasseur", "وحش ساحق" } },
    { "GREED_KNIGHT", { "Greed Knight", "贪婪骑士", "그리드 기사", "Caballero Greed", "Greed-Ritter", "Chevalier Greed", "فارس الطمع" } },
    { "GREED_ARCHER", { "Greed Archer", "贪婪弓箭手", "그리드 궁수", "Arquero Greed", "Greed-Bogenschütze", "Archer Greed", "رامي سهام الطمع" } },
    { "GREED_LURKER", { "Lurker (Pharaoh)", "潜伏怪 (法老)", "러커 (파라오)", "Acechador", "Lauerer", "Rôdeur", "المتربص (الفراعنة)" } },
 
    // Animals
    { "ANIMAL_DEER", { "Deer", "鹿", "사슴", "Ciervo", "Hirsch", "Cerf", "غزال" } },
    { "ANIMAL_RABBIT", { "Rabbit", "兔子", "토끼", "Conejo", "Hase", "Lapin", "أرنب بري" } },
    { "ANIMAL_BOAR", { "Wild Boar", "野猪", "멧돼지", "Jabalí", "Wildschwein", "Sanglier", "خنزير بري" } },
    { "ANIMAL_PIGLET", { "Piglet", "小野猪 (猪崽)", "새끼 멧돼지", "Jabato", "Frischling", "Marcassin", "خنزير بري صغير" } },

    // Mounts
    { "MOUNT_DEFAULT_HORSE", { "Default Horse", "基础马", "기본 말", "Caballo Básico", "Standard-Pferd", "Cheval de Base", "الحصان الافتراضي" } },
    { "MOUNT_FAST_HORSE", { "Swift Horse", "快马", "빠른 말", "Caballo Rápido", "Schnelles Pferd", "Cheval Rapide", "حصان سريع" } },
    { "MOUNT_STAMINA_HORSE", { "Stamina Horse", "耐力马", "지구력 말", "Caballo Resistencia", "Ausdauer-Pferd", "Cheval Endurance", "حصان قوة التحمل" } },
    { "MOUNT_BURST_HORSE", { "Burst Horse", "爆发冲刺马", "돌진 말", "Caballo Impulso", "Sprint-Pferd", "Cheval Sprint", "حصان الاندفاع السريع" } },
    { "MOUNT_WARHORSE", { "Warhorse", "战马", "군마", "Caballo de Guerra", "Schlachtross", "Cheval de Guerre", "حصان حربي" } },
    { "MOUNT_GRIFFIN", { "Griffin", "狮鹫", "그리폰", "Grifo", "Greif", "Griffon", "غريفين أسطوري" } },
    { "MOUNT_STAG", { "Great Stag", "巨角雄鹿", "숫사슴", "Gran Ciervo", "Großer Hirsch", "Grand Cerf", "أيل الغابة" } },
    { "MOUNT_BEAR", { "Great Bear", "狂暴巨熊", "큰 곰", "Gran Oso", "Großer Bär", "Grand Ours", "دب مفترس" } },
    { "MOUNT_LIZARD", { "Fire Lizard", "喷火蜥蜴", "불도마뱀", "Lagarto de Fuego", "Feuerechse", "Lézard de Feu", "تنين السحلية" } },
    { "MOUNT_UNICORN", { "Unicorn", "独角兽", "유니콘", "Unicornio", "Einhorn", "Licorne", "أحادي القرن" } },
    { "MOUNT_UNDEAD", { "Undead Steed", "亡灵战马", "언데드 말", "Corcel No-muerto", "Untotes Ross", "Destrier Mort-vivant", "حصان الأموات الأحياء" } },
    { "MOUNT_WOLF", { "Dire Wolf", "凶狼", "다이어 울프", "Lobo Huargo", "Schattenwolf", "Loup Terrible", "ذئب الغابة المتوحش" } },
    { "MOUNT_SLEIPNIR", { "Sleipnir (8-Leg)", "八足天马", "슬레이프니르", "Sleipnir", "Sleipnir", "Sleipnir", "سليبنير (ثماني القوائم)" } },
    { "MOUNT_KELPIE", { "Water Kelpie", "水怪凯尔派", "켈피", "Kelpie de Agua", "Wasser-Kelpie", "Kelpie des Eaux", "كيلبي (حصان الماء الأسطوري)" } },
    { "MOUNT_BOAR", { "Golden Boar", "金鬃野猪", "황금 멧돼지", "Jabalí Dorado", "Goldborste", "Sanglier d'Or", "خنزير بري ذهبي" } },
    { "MOUNT_DAYNIGHT", { "Day & Night Horse", "昼夜黑白马", "낮과 밤의 말", "Caballo Día y Noche", "Tag- & Nacht-Pferd", "Cheval Jour et Nuit", "حصان الليل والنهار" } },
    { "MOUNT_CATCART", { "Freya's Cat Cart", "芙蕾雅猫车", "고양이 마차", "Carro de Gatos", "Katzenwagen", "Char à Chats", "عربة قطط فريا" } },
    { "MOUNT_BEETLE", { "Stag Beetle", "巨型甲虫", "거대 딱정벌레", "Escarabajo", "Riesenkäfer", "Scarabée Géant", "خنفساء عملاقة" } },
    { "MOUNT_PEGASUS", { "Pegasus (Olympus)", "天马珀伽索斯", "페가수스", "Pegaso", "Pegasus", "Pégase", "بيغاسوس (الحصان المجنح)" } },
    { "MOUNT_CERBERUS", { "Cerberus (Hades)", "冥界三头犬", "케르베로스", "Cerbero", "Zerberus", "Cerbère", "سيربيروس (حارس العالم السفلي)" } },
    { "MOUNT_CHIMERA", { "Chimera", "奇美拉", "키메라", "Quimera", "Chimäre", "Chimère", "كيميرا أسطورية" } },
    { "MOUNT_DONKEY", { "Midas Donkey", "点金毛驴", "미다스 당나귀", "Burro de Midas", "Midas-Esel", "Âne de Midas", "حمار ميداس الذهبي" } },
    { "MOUNT_HIPPOCAMPUS", { "Hippocampus", "海马神兽", "히포캄포스", "Hipocampo", "Hippokamp", "Hippocampe", "حصان البحر الأسطوري" } },
    { "MOUNT_HOUND", { "Molossian Hound", "莫洛苏斯战犬", "몰로소스 견", "Sabueso Moloso", "Molosser-Hund", "Chien Molosse", "كلب حراسة وفي" } },
    { "MOUNT_SPIDER", { "Shadow Spider", "暗影巨蛛", "거미", "Araña Sombría", "Schattenspinne", "Araignée de l'Ombre", "عنكبوت الظلال العملاق" } },
    { "MOUNT_GAMIGIN", { "Gamigin (Deer)", "加米基灵鹿", "가미긴", "Gamigin", "Gamigin", "Gamigin", "جاميجين (غزال سحري)" } },
    { "MOUNT_RAINBOW", { "Rainbow Pony", "彩虹小马", "무지개 포니", "Poni Arcoíris", "Regenbogen-Pony", "Poney Arc-en-ciel", "المهر القوسي" } },
    { "MOUNT_CAMEL", { "Camel", "沙漠骆驼", "낙타", "Camello", "Kamel", "Chameau", "جمل الصحراء" } },
    { "MOUNT_CROCODILE", { "Crocodile", "尼罗鳄", "악어", "Cocodrilo", "Krokodil", "Crocodile", "تمساح النيل" } },
    { "MOUNT_BLACK_CAT", { "Black Cat", "神殿黑猫", "검은 고양이", "Gato Negro", "Schwarze Katze", "Chat Noir", "القط الأسود" } },
    { "MOUNT_SCARAB", { "Scarab", "圣甲虫", "스카라베", "Escarabajo Solar", "Skarabäus", "Scarabée", "الجعران المقدس" } },
    { "MOUNT_SCORPION", { "Scorpion", "沙漠巨蝎", "전갈", "Escorpión", "Skorpion", "Scorpion", "عقرب الصحراء" } },
    { "MOUNT_EGYPT_CHARIOT", { "Egypt Chariot", "埃及战车", "이집트 전차", "Carro Egipcio", "Ägyptischer Streitwagen", "Char Égyptien", "العربة المصرية" } },
    { "MOUNT_SKELETON_HORSE", { "Skeleton Horse", "骷髅战马", "해골 말", "Caballo Esqueleto", "Skelettpferd", "Cheval Squelette", "الحصان الهيكلي" } },

    // Lab Features
    { "SEASON_SPRING", { "Spring", "春季", "봄", "Primavera", "Frühling", "Printemps", "الربيع" } },
    { "SEASON_SUMMER", { "Summer", "夏季", "여름", "Verano", "Sommer", "Été", "الصيف" } },
    { "SEASON_AUTUMN", { "Autumn", "秋季", "가을", "Otoño", "Herbst", "Automne", "الخريف" } },
    { "SEASON_WINTER", { "Winter", "冬季", "겨울", "Invierno", "Winter", "Hiver", "الشتاء" } },
    { "WEATHER_CLEAR", { "Clear", "晴朗", "맑음", "Despejado", "Klar", "Clair", "صحو صافٍ" } },
    { "WEATHER_RAIN", { "Rain", "降雨", "비", "Lluvia", "Regen", "Pluie", "مطر" } },
    { "WEATHER_STORM", { "Storm", "风暴", "폭풍", "Tormenta", "Sturm", "Orage", "عاصفة رعدية" } },
    { "WEATHER_FOG", { "Fog", "浓雾", "안개", "Niebla", "Nebel", "Brouillard", "ضباب" } },
    { "BTN_SKIP_PHASE", { "Skip Day Phase", "跳过时间阶段", "시간 단계 건너뛰기", "Saltar Fase de Día", "Tagesphase Überspringen", "Passer la Phase du Jour", "تخطي فترة النهار" } },
    { "CHK_LOCK_SUMMER", { "Lock Summer Season", "锁定夏季", "여름 고정", "Bloquear Verano", "Sommer Sperren", "Verrouiller Été", "تثبيت فصل الصيف دائماً" } },
    { "CHK_CLEAR_WEATHER", { "Clear Weather", "晴朗天气 (无雨雪)", "맑은 날씨", "Clima Despejado", "Klares Wetter", "Temps Clair", "إزالة الطقس السيئ والضباب" } },
    { "CHK_DISABLE_BLOOD", { "Disable Blood Moon", "禁用血月之夜", "블러드문 비활성화", "Desactivar Luna de Sangre", "Blutmond Deaktivieren", "Désactiver la Lune de Sang", "تعطيل قمر الدم" } },
    { "CHK_BUOYANT", { "Buoyant Currency", "金币漂浮不沉", "코인 물에 뜸", "Monedas Flotantes", "Schwimmende Münzen", "Monnaie Flottante", "عملات طافية (لا تغرق في الماء)" } },
    { "CHK_REPAIR_WALLS", { "Indestructible Walls", "无敌城墙", "무적 성벽", "Muros Indestructibles", "Unzerstörbare Mauern", "Murs Indestructibles", "أسوار لا تُدمَّر" } },
    { "CHK_AUTO_REPAIR_WALLS", { "Auto-Repair Damaged Walls", "城墙自动修复", "손상된 성벽 자동 수리", "Auto-Reparar Muros", "Mauern Auto-Reparieren", "Réparation Auto des Murs", "إصلاح الأسوار المتضررة تلقائياً" } },
    { "CHK_INST_CASTLE", { "Instant Castle Upgrade", "城堡瞬间升级", "성 즉시 업그레이드", "Castillo Instantáneo", "Sofortige Burg", "Château Instantané", "ترقية فورية للقلعة" } },
    { "CHK_INST_DAY", { "Instant Day Skip", "瞬间跳过白天", "낮 즉시 넘기기", "Salto Día Instantáneo", "Tag Sofort Überspringen", "Passer Jour Instantané", "تخطي اليوم فورياً" } },
    { "CHK_ANIMAL_BOOST", { "Animal Spawn Boost", "野生动物加速生成", "야생동물 스폰 증가", "Aumento Animales", "Tier-Spawns Erhöhen", "Boost Faune", "زيادة معدل ظهور الحيوانات" } },
    { "CHK_NO_CROWN_STEAL", { "No Crown Stealing", "防止小偷窃取王冠", "왕관 도난 방지", "Evitar Robo de Corona", "Kein Kronenraub", "Empêcher le Vol de Couronne", "حماية التاج من السرقة" } },
    { "SLD_RECRUIT_CAP", { "Recruit Cap (0=default)", "招募上限 (0=默认)", "모집 한도 (0=기본)", "Límite Reclutas", "Rekrutierungslimit", "Limite Recrues", "الحد الأقصى للتجنيد (0=تلقائي)" } },
    { "CHK_FIRE_ARROWS", { "Flaming Arrows (AoE & Burn Damage)", "点燃火焰箭矢 (范围灼烧伤害)", "불화살 발사 (광역 및 화상 피해)", "Flechas Flamígeras (Daño Área/Quemadura)", "Feuerpfeile (Flächen- & Brandschaden)", "Flèches Enflammées (Zone & Brûlure)", "سهام نارية (ضرر حارق ومحيطي)" } },
    { "CHK_ARCHER_BOOST", { "Archer Fire Rate Boost", "弓箭手高速射击", "궁수 연사 속도 강화", "Arqueros Rápidos", "Schnellfeuer-Bogenschützen", "Archers Tir Rapide", "تعزيز سرعة إطلاق السهام" } },
    { "SLD_ARCHER_FIRE_RATE", { "Archer Fire Rate Multiplier", "弓箭手射速倍率", "궁수 연사 속도 배율", "Multiplicador Disparo Arqueros", "Bogenschützen Feuerrate", "Cadence de Tir des Archers", "مضاعف سرعة رماة السهام" } },
    { "CHK_HOUSING", { "Rapid Citizen Housing", "快速民居入住", "시민 주택 입주 가속", "Alojamiento Rápido", "Schnelles Wohnen", "Logement Citoyen Rapide", "إسكان سريع للمواطنين" } },
    { "CHK_BERSERKER_RAGE", { "Berserker Rage Mode", "狂战士狂暴模式", "광전사 분노 모드", "Modo Furia Berserker", "Berserker-Zorn", "Rage du Berserker", "وضعية غضب المحارب الهائج" } },
    { "CHK_NINJA_SPEED", { "Ninja Speed Boost", "忍者速度增幅", "닌자 속도 강화", "Velocidad Ninja", "Ninja-Tempo", "Vitesse Ninja", "تعزيز سرعة النينجا" } },
    { "CHK_ELITE_KNIGHTS", { "Elite Knights", "皇家精锐骑士", "엘리트 기사", "Caballeros Élite", "Elite-Ritter", "Chevaliers d'Élite", "فرسان النخبة المدربون" } },
    { "CHK_FARM_OUTPUT", { "Farm Output Boost", "农场高额产出", "농장 생산량 증가", "Salida Granja", "Farm-Ertrag", "Rendement Ferme", "مضاعفة إنتاج المزارع" } },
    { "CHK_TOWER_BOOST", { "Tower Fire Boost", "箭塔射速增幅", "방어탑 연사 강화", "Disparo de Torre", "Turm-Feuer", "Tirs de Tour", "تعزيز إطلاق نيران الأبراج" } },
    { "SLD_TOWER_FIRE_RATE", { "Tower Fire Rate Multiplier", "箭塔射速倍率", "방어탑 연사 속도 배율", "Multiplicador Disparo Torres", "Turm Feuerrate", "Cadence de Tir des Tours", "مضاعف سرعة نيران البرج" } },
    { "CHK_BALLISTA_BOOST", { "Ballista Boost", "弩炮性能增强", "발리스타 강화", "Mejora Ballesta", "Ballisten-Verstärkung", "Boost Baliste", "تعزيز أداء العرادة" } },
    { "SLD_BALLISTA_RELOAD", { "Ballista Reload Time", "弩炮装填时间", "발리스타 재장전 시간", "Recarga Ballesta", "Ballisten-Nachladezeit", "Recharge Baliste", "سرعة إعادة تحميل العرادة" } },
    { "SLD_BALLISTA_SPEED", { "Ballista Bolt Speed", "弩炮弹道飞行速度", "발리스타 볼트 속도", "Velocidad Proyectil Ballesta", "Bolzen-Tempo", "Vitesse Trait Baliste", "سرعة مقذوف العرادة" } },
    { "CHK_CATAPULT_BOOST", { "Catapult Boost", "投石车威力增强", "투석기 강화", "Mejora Catapulta", "Katapult-Verstärkung", "Boost Catapulte", "تعزيز أداء المنجنيق" } },
    { "SLD_CATAPULT_RELOAD", { "Catapult Reload Time", "投石车装填时间", "투석기 재장전 시간", "Recarga Catapulta", "Katapult-Nachladezeit", "Recharge Catapulte", "سرعة إعادة تحميل المنجنيق" } },
    { "SLD_CATAPULT_SPEED", { "Catapult Attack Range", "投石车攻击射程", "투석기 공격 사거리", "Alcance Catapulta", "Katapult-Reichweite", "Portée Catapulte", "سرعة مقذوف المنجنيق" } },
    { "SEC_SPACE_BOULDER", { "BOULDER LAUNCH CHEAT (SPACEBAR)", "发射巨石作弊 (空格键)", "바위 발사 치트 (스페이스바)", "LANZAR ROCA (ESPACIO)", "FELSBROCKEN SCHLEUDERN (LEERTASTE)", "LANCER ROCHER (ESPACE)", "إطلاق صخرة المنجنيق (مفتاح المسافة)" } },
    { "SLD_SPACE_BOULDER_SPEED", { "Space Boulder Speed", "空格巨石飞行速度", "스페이스바 바위 비행 속도", "Velocidad Roca", "Fels-Tempo", "Vitesse Rocher", "سرعة الصخرة (مفتاح المسافة)" } },
    { "CHK_CHARGE_DMG", { "Charge Damage Boost", "坐骑冲刺伤害增强", "돌진 공격력 강화", "Daño de Carga", "Sturmangriff-Schaden", "Boost Dégâts Charge", "تعزيز ضرر اندفاع الحصان" } },
    { "CHK_AUTO_FEED_MOUNT", { "Auto-Feed Mount (Always Well-Fed)", "自动喂养坐骑 (常驻饱腹)", "탈것 자동 먹이 (항상 포만감)", "Auto-Alimentar Montura", "Reittier Auto-Füttern", "Nourrir Monture Auto", "إطعام الحصان تلقائياً" } },
    { "CHK_AUTO_PAY_SHRINES", { "Auto-Pay Nearby Coin Shrines", "经过自动激活金币神像", "근처 코인 신단 자동 활성화", "Auto-Pagar Altares Cercanos", "Nahe Münz-Schreine Auto-Zahlen", "Auto-Payer Autels Proches", "تفعيل المعابد القريبة تلقائياً" } },
    { "SLD_AURA_DUR", { "Buff Aura Duration", "光环持续时间", "버프 오라 지속시간", "Duración Aura", "Aura-Dauer", "Durée Aura", "مدة هالة التعزيز" } },

    // Hard Mode
    { "SLD_ENEMY_WAVE", { "Enemy Wave Size", "敌袭波次数量倍率", "웨이브 크기 배율", "Tamaño de Oleada", "Feindeswellen-Größe", "Taille des Vagues", "حجم موجات الأعداء" } },
    { "SLD_ENEMY_SPEED_H", { "Enemy Move Speed", "敌人移动速度", "적 이동 속도", "Velocidad Enemigo", "Feind-Tempo", "Vitesse Ennemi", "سرعة حركة الأعداء" } },
    { "SLD_PORTAL_SPAWN_H", { "Portal Spawn Rate", "传送门生成速率", "포털 소환 주기", "Tasa Portales", "Portal-Rate", "Taux Portails", "معدل خروج الأعداء من البوابة" } },
    { "SLD_QUEEN_HP", { "Greed Queen HP", "贪婪女王生命倍率", "그리드 여왕 체력", "Salud Reina Greed", "Greed-Königin LP", "PV Reine Greed", "نقاط صحة ملكة الطمع" } },
    { "SLD_DIRECTOR_H", { "Director Threat Scale", "AI 威胁指数", "AI 위협 지수", "Nivel de Amenaza", "KI-Bedrohungsgrad", "Indice de Menace IA", "مقياس تهديد موجه اللعبة" } },
    { "TXT_NOTE_CROWN", { "Note: Crown stealing prevention takes effect on the next wave attack.", "注意: 防夺王冠在下一次波次生效。", "참고: 왕관 탈취 방지는 다음 웨이브 공격부터 적용됩니다.", "Nota: Evitar robo de corona surte efecto en el próximo ataque.", "Hinweis: Kronenraub-Schutz wird bei der nächsten Welle aktiv.", "Note : La protection contre le vol s'applique à la prochaine vague.", "ملاحظة: تفعيل حماية التاج يسري بدءاً من الهجوم القادم." } },

    // Spawner Tab & Location
    { "SLD_SPAWN_AMOUNT", { "Spawn Amount (1 - 50)", "生成数量 (1 - 50)", "소환 수량 (1 - 50)", "Cantidad a Generar (1 - 50)", "Spawn-Menge (1 - 50)", "Quantité à Générer (1 - 50)", "عدد وحدات الاستدعاء (1 - 50)" } },
    { "TXT_SPAWN_LOC", { "Spawn Location:", "生成位置:", "소환 위치:", "Ubicación de Aparición:", "Spawn-Ort:", "Lieu d'Apparition :", "موقع الاستدعاء:" } },
    { "OPT_CAMPFIRE", { "Campfire Center", "主城营火中心", "야영지 중심", "Centro de Campamento", "Lagerfeuer-Zentrum", "Centre du Feu de Camp", "مخيم المملكة الرئيسي" } },
    { "OPT_MONARCH", { "Monarch Position", "君主当前位置", "군주 현재 위치", "Posición del Monarca", "Monarchen-Position", "Position du Monarque", "موقع الحاكم الحالي" } },
    { "TIP_NOT_AVAIL", { "Not available in this campaign", "当前战役不可用", "현재 캠페인에서 사용 불가", "No disponible en esta campaña", "In dieser Kampagne nicht verfügbar", "Non disponible dans cette campagne", "غير متاح في هذه الحملة" } },
    { "TIP_MOUNT_EXISTS", { "This mount already exists on the island", "该坐骑已在当前岛屿存在", "이 탈것은 이미 섬에 존재합니다", "Esta montura ya existe en la isla", "Dieses Reittier existiert bereits auf der Insel", "Cette monture existe déjà sur l'île", "هذا الحصان متواجد بالفعل على الجزيرة" } },

    // Main Tab Extras
    { "FOOT_F1_TOGGLE", { " F1: Toggle Menu", " F1: 呼出/隐藏菜单", " F1: 메뉴 토글", " F1: Alternar Menú", " F1: Menü Umschalten", " F1: Basculer le Menu", " F1: إظهار/إخفاء القائمة" } },
    { "CHK_MAP_REVEAL", { "Minimap Reveal All (Ctrl+F)", "小地图全图透视 (Ctrl+F)", "미니맵 전체 공개 (Ctrl+F)", "Minimapa Revelar Todo (Ctrl+F)", "Minikarte Alles Aufdecken (Ctrl+F)", "Mini-carte Révéler Tout (Ctrl+F)", "كشف كامل الخريطة (Ctrl+F)" } },
    { "LBL_STAM_STYLE", { "Energy Bar Style: [%s]", "耐力条样式: [%s]", "스태미나 스타일: [%s]", "Estilo de Barra: [%s]", "Ausdauerleiste-Stil: [%s]", "Style de Barre : [%s]", "نمط شريط الطاقة: [%s]" } },
    { "LBL_STAM_POS", { "Energy Bar Pos: [%s]", "耐力条位置: [%s]", "스태미나 위치: [%s]", "Posición de Barra: [%s]", "Ausdauerleiste-Pos: [%s]", "Position de Barre : [%s]", "موقع شريط الطاقة: [%s]" } },
    { "TXT_DISPLAY_HINT", { "Adjust Menu & Font Size for 4K / High-DPI monitors:", "调整4K与高分辨率显示屏的菜单与字体大小:", "4K 및 고해상도 모니터용 메뉴/글꼴 크기 조절:", "Ajustar Menú y Fuente para Pantallas 4K / High-DPI:", "Menü- & Schriftgröße für 4K / High-DPI anpassen:", "Ajuster Menu & Police pour Écrans 4K / Haute Résolution :", "تعديل مقياس الواجهة والخط لشاشات 4K وشاشات العرض العالية:" } },

    // Cheats Tab Sliders
    { "SLD_ARTEMIS_COUNT", { "Artemis Arrow Count", "阿尔忒弥斯箭矢数量", "아르테미스 화살 개수", "Cantidad de Flechas Artemisa", "Artemis Pfeilanzahl", "Nombre de Flèches d'Artémis", "عدد سهام أرتميس" } },
    { "SLD_ARTEMIS_RANGE", { "Artemis Arrow Range", "阿尔忒弥斯射程倍率", "아르테미스 사거리 배율", "Alcance de Flechas Artemisa", "Artemis Pfeilreichweite", "Portée des Flèches d'Artémis", "مدى سهام أرتميس" } },
    { "SLD_ARTEMIS_DMG", { "Artemis Arrow Damage", "阿尔忒弥斯伤害倍率", "아르테미스 공격力 배율", "Daño de Flechas Artemisa", "Artemis Pfeilschaden", "Dégâts des Flèches d'Artémis", "ضرر سهام أرتميس" } },
    { "SLD_BAG_DROP", { "Bag Drop Rate", "钱袋掉落倍率", "자루 드롭 배율", "Tasa de Caída de Bolsa", "Beutel-Droprate", "Taux de Chute de Bourse", "معدل إلقاء العملات من المحفظة" } },

    // Thor's Hammer
    { "SEC_THOR", { "THOR'S HAMMER CONTROLS", "雷神之锤强化控制", "토르의 망치 제어", "CONTROLES DEL MARTILLO DE THOR", "THORS HAMMER-STEUERUNG", "CONTRÔLES DU MARTEAU DE THOR", "تحكم مطرقة ثور" } },
    { "SLD_THOR_STRIKES", { "Thor Lightning Strikes", "雷神之锤雷击数量", "토르 낙뢰 개수", "Rayos de Thor", "Thor Blitze", "Éclairs de Thor", "عدد صواعق البرق" } },
    { "SLD_THOR_RANGE", { "Thor Strike Radius", "雷神之锤落雷范围", "토르 타격 반경", "Radio de Rayos de Thor", "Thor Schlagradius", "Rayon d'Impact de Thor", "نطاق ضربة البرق" } },
    { "SLD_THOR_DMG", { "Thor Strike Damage", "雷神之锤落雷伤害", "토르 타격 피해량", "Daño de Rayos de Thor", "Thor Schlagschaden", "Dégâts d'Impact de Thor", "ضرر ضربة البرق" } },
    { "SLD_THOR_COOLDOWN", { "Thor Cooldown Scale", "雷神之锤冷却时间倍率", "토르 쿨다운 배율", "Enfriamiento de Thor", "Thor Abklingzeit", "Temps de Recharge de Thor", "مقياس وقت إعادة شحن المطرقة" } },

    // Lab Headers
    { "SEC_BALLISTA", { "BALLISTA CONTROLS", "弩炮控制与强化", "발리스타 제어 및 강화", "CONTROLES DE BALLESTA", "BALLISTEN-STEUERUNG", "CONTRÔLES DE BALISTE", "تحكم العرادة" } },
    { "SEC_CATAPULT", { "CATAPULT CONTROLS", "投石车控制与强化", "투석기 제어 및 강화", "CONTROLES DE CATAPULTA", "KATAPULT-STEUERUNG", "CONTRÔLES DE CATAPULTE", "تحكم المنجنيق" } },

    // Logs Tab Controls
    { "SEC_LIVE_LOGS", { "LIVE MOD & ACTION LOGS", "模组实时操作日志", "모드 실시간 동작 로그", "REGISTRO DE ACCIONES EN VIVO", "LIVE-MOD & AKTIONS-PROTOKOLL", "JOURNAL D'ACTIONS DU MOD EN DIRECT", "سجل الأحداث والعمليات المباشر" } },
    { "CHK_AUTO_SCROLL", { "Auto-Scroll", "自动滚动", "자동 스크롤", "Desplazamiento Automático", "Automatisches Scrollen", "Défilement Automatique", "تمرير تلقائي" } },
    { "HNT_FILTER", { "Filter...", "搜索过滤...", "필터...", "Filtrar...", "Filtern...", "Filtrer...", "تصفية السجلات..." } },

    // Monitor Control Center (Tab 5)
    { "SUB_DEMOGRAPHICS", { "Demographics", "王国概况", "인구 현황", "Demografía", "Demografie", "Démographie", "التركيبة السكانية" } },
    { "SUB_POIS", { "POI Directory", "地标名录", "주요 지점", "Directorio POI", "POI-Verzeichnis", "Répertoire des POI", "دليل المعالم" } },
    { "SUB_CATALOG", { "Encyclopedia", "图鉴百科", "도감 백과", "Enciclopedia", "Enzyklopädie", "Encyclopédie", "الموسوعة الشاملة" } },
    { "SUB_RADAR", { "Defense Radar", "防卫雷达", "방어 레이더", "Radar Defensivo", "Verteidigungs-Radar", "Radar de Défense", "رادار الدفاع" } },
    { "SUB_PREFS", { "Preferences", "HUD设置", "설정 및 HUD", "Preferencias", "Einstellungen", "Préférences", "تفضيلات المراقبة" } },
    { "SEC_REIGN_TIME", { "KINGDOM REIGN & TIME", "王国纪年与时间", "왕국 연대 및 시간", "REINADO Y TIEMPO", "HERRSCHAFT & ZEIT", "RÈGNE & TEMPS", "فترة الحكم والتوقيت" } },
    { "LBL_ISLAND", { "Island: %d", "岛屿: %d", "섬: %d", "Isla: %d", "Insel: %d", "Île : %d", "الجزيرة: %d" } },
    { "LBL_DAY", { "Day: %d", "天数: %d", "일차: %d", "Día: %d", "Tag: %d", "Jour : %d", "اليوم: %d" } },
    { "LBL_SEASON", { "Season: %s", "季节: %s", "계절: %s", "Estación: %s", "Jahreszeit: %s", "Saison : %s", "الفصل: %s" } },
    { "LBL_TECH", { "Tech: %s", "科技: %s", "기술: %s", "Tecnología: %s", "Technologie: %s", "Technologie : %s", "العصر التقني: %s" } },
    { "TECH_IRON", { "Iron Age", "铁器时代", "철기 시대", "Edad de Hierro", "Eisenzeit", "Âge de Fer", "العصر الحديدي" } },
    { "TECH_STONE", { "Stone Age", "石器时代", "석기 시대", "Edad de Piedra", "Steinzeit", "Âge de Pierre", "العصر الحجري" } },
    { "TECH_WOOD", { "Wood (Base)", "木器时代 (基础)", "목재 (기본)", "Madera (Base)", "Holz (Basis)", "Bois (Base)", "العصر الخشبي (الأساسي)" } },
    { "SEC_POP_CENSUS", { "POPULATION CENSUS", "人口普查", "인구 조사", "CENSO DE POBLACIÓN", "VOLKSZÄHLUNG", "RECENSEMENT DE LA POPULATION", "التعداد السكاني" } },
    { "LBL_TOTAL_CIT", { "Total Citizens: %d", "王国总公民: %d", "총 시민: %d", "Ciudadanos Totales: %d", "Bürger Gesamt: %d", "Citoyens Totaux : %d", "إجمالي المواطنين: %d" } },
    { "LBL_PEASANTS", { "Peasants (Free): %d", "待工平民/无职业: %d", "대기 시민: %d", "Campesinos (Libres): %d", "Freie Bauern: %d", "Paysans (Sans emploi) : %d", "مواطنون أحرار: %d" } },
    { "LBL_ARCHERS", { "Archers: %d", "弓手数量: %d", "궁수: %d", "Arqueros: %d", "Bogenschützen: %d", "Archers : %d", "رماة السهام: %d" } },
    { "LBL_BUILDERS", { "Builders: %d", "工匠数量: %d", "일꾼: %d", "Constructores: %d", "Baumeister: %d", "Bâtisseurs : %d", "عمال البناء: %d" } },
    { "LBL_FARMERS", { "Farmers: %d", "农夫数量: %d", "농부: %d", "Granjeros: %d", "Bauern: %d", "Fermiers : %d", "المزارعون: %d" } },
    { "LBL_PIKEMEN", { "Spearmen / Pikemen: %d", "长矛手/枪兵: %d", "창병: %d", "Lanceros / Piqueros: %d", "Pikeniere: %d", "Lanciers : %d", "حملة الرماح: %d" } },
    { "LBL_NINJAS", { "Ninjas: %d", "忍者数量: %d", "닌자: %d", "Ninjas: %d", "Ninjas: %d", "Ninjas : %d", "النينجا: %d" } },
    { "LBL_BERSERKERS", { "Berserkers: %d", "狂战士: %d", "광전사: %d", "Berserkers: %d", "Berserker: %d", "Berserkers : %d", "المحاربون الهائجون: %d" } },
    { "LBL_JAVELINS", { "Javelin Throwers: %d", "标枪手: %d", "투창병: %d", "Lanzadores de Jabalina: %d", "Speerwerfer: %d", "Lanceurs de Javelot : %d", "رماة الرمح: %d" } },
    { "LBL_KNIGHTS", { "Knights & Squires: %d", "骑士与随从: %d", "기사 및 종자: %d", "Caballeros y Escuderos: %d", "Ritter & Knappen: %d", "Chevaliers & Écuyers : %d", "الفرسان والمرافقون: %d" } },
    { "LBL_SQUIRES", { "Squires (Unupgraded): %d", "随从护卫 (未晋升): %d", "종자 (미승급): %d", "Escuderos (Sin Mejorar): %d", "Knappen: %d", "Écuyers (Non promus) : %d", "مرافقو فرسان (غير مرقين): %d" } },
    { "LBL_PROMOTED_KNIGHTS", { "Promoted Knights: %d", "受封骑士 (重装): %d", "승급 기사 (중무装): %d", "Caballeros Mejorados: %d", "Beförderte Ritter: %d", "Chevaliers Promus : %d", "فرسان مرقون: %d" } },
    { "LBL_VAGRANTS", { "Wild Vagrants (Camps): %d", "野外流民营地: %d", "방랑자 캠프: %d", "Vagabundos (Campamentos): %d", "Wilde Vagabunden (Lager): %d", "Vagabonds (Camps) : %d", "متشردو المخيمات: %d" } },
    { "SEC_FORTIFICATIONS", { "FORTIFICATIONS & EXPANSION", "防御工事与领土扩张", "방어선 및 영토 확장", "FORTIFICACIONES Y EXPANSIÓN", "BEFESTIGUNG & EXPANSION", "FORTIFICATIONS & EXPANSION", "التحصينات والتوسع" } },
    { "LBL_WALLS", { "Standing Walls: %d", "完好城墙: %d", "성벽 수: %d", "Muros en Pie: %d", "Stehende Mauern: %d", "Murs Debout : %d", "الأسوار القائمة: %d" } },
    { "LBL_PORTALS", { "Intact Greed Portals: %d", "未损传送门: %d", "온전한 포털: %d", "Portales Greed Intactos: %d", "Intakte Portale: %d", "Portails Greed Intacts : %d", "بوابات الطمع السليمة: %d" } },
    { "LBL_WEST_WALL", { "Western Frontier: X=%.1f", "西侧防线前沿: X=%.1f", "서쪽 전선: X=%.1f", "Frontera Occidental: X=%.1f", "Westliche Grenze: X=%.1f", "Frontière Ouest : X=%.1f", "الجبهة الغربية: X=%.1f" } },
    { "LBL_EAST_WALL", { "Eastern Frontier: X=%.1f", "东侧防线前沿: X=%.1f", "동쪽 전선: X=%.1f", "Frontera Oriental: X=%.1f", "Östliche Grenze: X=%.1f", "Frontière Est : X=%.1f", "الجبهة الشرقية: X=%.1f" } },
    { "SEC_MONARCH_STATUS", { "MONARCH STATUS", "君主状态与资产", "군주 상태 및 자산", "ESTADO DEL MONARCA", "MONARCHEN-STATUS", "STATUT DU SOUVERAIN", "حالة الحاكم والممتلكات" } },
    { "LBL_WALLET_COINS", { "Wallet Coins: %d", "随身金币: %d", "소지 코인: %d", "Monedas en Monedero: %d", "Münzen in Börse: %d", "Pièces en Bourse : %d", "عملات المحفظة: %d" } },
    { "LBL_POUCH_GEMS", { "Pouch Gems: %d", "宝石袋数量: %d", "보석 주머니: %d", "Gemas en Bolsa: %d", "Edelsteine im Beutel: %d", "Gemmes dans Bourse : %d", "جواهر الكيس: %d" } },
    { "LBL_STEED", { "Steed: %s", "当前坐骑: %s", "탑승 탈것: %s", "Montura: %s", "Reittier: %s", "Monture : %s", "الحصان: %s" } },
    { "LBL_STAMINA_FED", { "Stamina: %.0f%% (Fed: %.0fs)", "耐力: %.0f%% (饱食加速: %.0f秒)", "스태미나: %.0f%% (포만감: %.0f초)", "Estamina: %.0f%% (Alimentado: %.0fs)", "Ausdauer: %.0f%% (Gefüttert: %.0fs)", "Endurance : %.0f%% (Nourri : %.0fs)", "طاقة الجري: %.0f%% (إطعام: %.0f ثانية)" } },
    { "SEC_ISLAND_POIS", { "ISLAND LANDMARKS & POINTS OF INTEREST", "岛屿地标与兴趣点名录", "섬 주요 지표 및 관심 지점", "PUNTOS DE INTERÉS DE LA ISLA", "INSEL-SEHENSWÜRDIGKEITEN & POIS", "POINTS D'INTÉRÊT DE L'ÎLE", "معالم الجزيرة والنقاط المهمة" } },
    { "LBL_SEARCH_FILTER", { "Search Filter", "搜索过滤", "검색 필터", "Filtro de Búsqueda", "Suchfilter", "Filtre de Recherche", "تصفية البحث" } },
    { "TH_NAME", { "Name", "名称", "이름", "Nombre", "Name", "Nom", "الاسم" } },
    { "TH_CATEGORY", { "Category", "类别", "분류", "Categoría", "Kategorie", "Catégorie", "الفئة" } },
    { "TH_COORD_X", { "Coord X", "坐标 X", "좌표 X", "Coord X", "Koordinate X", "Coordonnée X", "الإحداثي X" } },
    { "TH_DISTANCE", { "Distance", "距离", "거리", "Distancia", "Distanz", "Distance", "المسافة" } },
    { "TH_ACTION", { "Action", "操作", "동작", "Acción", "Aktion", "Action", "الإجراء" } },
    { "BTN_TELEPORT", { "Teleport", "瞬间传送", "순간이동", "Teletransportar", "Teleportieren", "Téléporter", "انتقال فوري" } },
    { "CAT_BUILDING", { "Building", "建筑设施", "건물", "Edificio", "Gebäude", "Bâtiment", "منشأة" } },
    { "CAT_CAMP", { "Camp", "流民营地", "캠프", "Campamento", "Lager", "Camp", "مخيم" } },
    { "CAT_ENEMY", { "Enemy", "敌对势力", "적", "Enemigo", "Feind", "Ennemi", "عدو" } },
    { "CAT_MOUNT", { "Mount", "坐骑", "탈것", "Montura", "Reittier", "Monture", "حصان/ممتطى" } },
    { "CAT_SPECIAL", { "Special", "特殊地标", "특수", "Especial", "Spezial", "Spécial", "معلم خاص" } },
    { "SEC_ENCYCLOPEDIA", { "KINGDOM ILLUSTRATED ENCYCLOPEDIA", "王国图鉴百科大全", "왕국 도감 백과사전", "ENCICLOPEDIA ILUSTRADA DE KINGDOM", "ILLUSTRIERTE KINGDOM-ENZYKLOPÄDIE", "ENCYCLOPÉDIE ILLUSTRÉE DE KINGDOM", "موسوعة المملكة المصورة" } },
    { "LBL_OVERVIEW", { "Overview:", "属性概览:", "개요:", "Descripción General:", "Übersicht:", "Vue d'Ensemble :", "نظرة عامة:" } },
    { "LBL_TACTICAL_GUIDE", { "Tactical Guidance:", "战术指引与建议:", "전술 지침:", "Guía Táctica:", "Taktischer Leitfaden:", "Guide Tactique :", "التوجيه التكتيكي:" } },
    { "SEC_RADAR_DEFENSE", { "FRONTIER DEFENSE INTEGRITY", "前哨防线完整度", "전방 방어선 건전도", "INTEGRIDAD DE DEFENSA FRONTERIZA", "INTEGRITÄT DER GRENZVERTEIDIGUNG", "INTÉGRITÉ DE DÉFENSE FRONTALIÈRE", "سلامة دفاعات الحدود" } },
    { "LBL_WEST_OUTER", { "Western Outer Wall (X: %.1f)", "西侧最外城墙 (X: %.1f)", "서쪽 외벽 (X: %.1f)", "Muro Exterior Occidental (X: %.1f)", "Westliche Außenmauer (X: %.1f)", "Mur Extérieur Ouest (X: %.1f)", "السور الخارجي الغربي (X: %.1f)" } },
    { "LBL_EAST_OUTER", { "Eastern Outer Wall (X: %.1f)", "东侧最外城墙 (X: %.1f)", "동쪽 외벽 (X: %.1f)", "Muro Exterior Oriental (X: %.1f)", "Östliche Außenmauer (X: %.1f)", "Mur Extérieur Est (X: %.1f)", "السور الخارجي الشرقي (X: %.1f)" } },
    { "STA_BREACHED", { "BREACHED", "已被突破", "돌파됨", "BRECHA", "DURCHBROCHEN", "BRÈCHE", "تم الاختراق" } },
    { "STA_SECURE", { "SECURE", "安全完好", "안전함", "SEGURO", "SICHER", "SÉCURISÉ", "آمن وسليم" } },
    { "SEC_GREED_RADAR", { "GREED INVASION RADAR", "贪婪入侵预警雷达", "그리드 침공 레이더", "RADAR DE INVASIÓN GREED", "GREED-INVASIONS-RADAR", "RADAR D'INVASION GREED", "رادار غزو وحوش الطمع" } },
    { "MSG_RADAR_CLEAR", { "[ CLEAR ] No active Greed swarms detected on this island.", "[ 安全 ] 当前岛屿未侦测到逼近的贪婪敌袭群。", "[ 안전 ] 이 섬에서 접근 중인 그리드 무리가 감지되지 않았습니다.", "[ DESPEJADO ] No se detectan hordas de Greed en esta isla.", "[ FREI ] Keine aktiven Greed-Schwärme auf dieser Insel entdeckt.", "[ SÉCURISÉ ] Aucun essaim de Greed détecté sur cette île.", "[ آمن ] لم يتم رصد أي حشود لوحوش الطمع في الجزيرة." } },
    { "DIR_W_TO_E", { "West -> East", "西 -> 东", "서 -> 동", "Oeste -> Este", "Westen -> Osten", "Ouest -> Est", "من الغرب إلى الشرق" } },
    { "DIR_E_TO_W", { "East -> West", "东 -> 西", "동 -> 서", "Este -> Oeste", "Osten -> Westen", "Est -> Ouest", "من الشرق إلى الغرب" } },
    { "SEC_LABOR_DIAG", { "LABOR DEFICIT DIAGNOSTICS", "劳动力分配与短缺诊断", "노동력 결핍 진단", "DIAGNÓSTICO DE DÉFICIT LABORAL", "ARBEITSKRÄFTE-DIAGNOSE", "DIAGNOSTIC DE DÉFICIT DE MAIN-D'ŒUVRE", "تشخيص عجز القوى العاملة" } },
    { "MSG_LABOR_OK", { "[ OPTIMAL ] Labor allocation is healthy. Builders and archers are staffed.", "[ 良好 ] 人口分配健康，工匠与弓手配比充足。", "[ 적정 ] 노동력 배분이 양호합니다. 일꾼과 궁수가 충분합니다.", "[ ÓPTIMO ] Asignación laboral saludable. Constructores y arqueros dotados.", "[ OPTIMAL ] Arbeitskräfteverteilung ist optimal. Ausreichend Baumeister & Bogenschützen.", "[ OPTIMAL ] Répartition du travail saine. Bâtisseurs et archers pourvus.", "[ مثالي ] توزيع القوى العاملة ممتاز؛ عمال البناء والرماة متوفرون." } },
    { "SEC_HUD_CONTROLS", { "ON-SCREEN HUD SUITE CONTROLS", "屏幕HUD界面组件控制", "화면 HUD 구성요소 제어", "CONTROLES DE LA SUITE HUD", "BILDSCHIRM-HUD-STEUERUNG", "CONTRÔLES DE LA SUITE HUD", "التحكم في واجهات العرض على الشاشة" } },
    { "CHK_KINGDOM_CARD", { "Show Kingdom Overview Card (Bottom-Left)", "显示左下角王国监控卡片", "좌측 하단 왕국 요약 카드 표시", "Mostrar Tarjeta Resumen del Reino (Inferior Izq.)", "Königreich-Übersichtskarte anzeigen (Unten Links)", "Afficher la Carte de Statut (Bas Gauche)", "إظهار بطاقة نظرة عامة على المملكة (أسفل اليسار)" } },
    { "CHK_TACTICAL_ALERTS", { "Show Dynamic Tactical Alerts Banner", "显示动态战术警报横幅", "동적 전술 경보 배너 표시", "Mostrar Pancarta de Alertas Tácticas", "Dynamisches Warnbanner anzeigen", "Afficher la Bannière d'Alertes Tactiques", "إظهار شريط التنبيهات التكتيكية المباشرة" } },
    { "CHK_PROXIMITY_INSPECT", { "Show Proximity Landmark Inspector", "显示邻近地标详情检查器", "주변 지표 상세 정보 표시", "Mostrar Inspector de Puntos Cercanos", "Proximitäts-Inspektor anzeigen", "Afficher l'Inspecteur de Proximité", "إظهار فاحص المعالم القريبة" } },
    { "SEC_MAP_CONTROLS", { "MAPPING CONTROLS", "小地图功能控制", "지도 제어", "CONTROLES DE MAPA", "KARTEN-STEUERUNG", "CONTRÔLES DE CARTE", "التحكم في الخريطة" } },
    { "CHK_MAP_ENABLE", { "Enable Interactive Map (M)", "启用顶部交互小地图 (按M键呼出)", "대화형 지도 활성화 (M)", "Habilitar Mapa Interactivo (M)", "Interaktive Karte aktivieren (M)", "Activer la Carte Interactive (M)", "تفعيل الخريطة التفاعلية (M)" } },
    { "CHK_NEARBY_DEFAULT", { "Default to Nearby 260m Zoom", "默认居中附近260米视图", "기본 260m 근처 확대 뷰", "Vista Cercana Predeterminada 260m", "Standardmäßig 260m Nahansicht", "Vue Rapprochée par Défaut (260m)", "البدء الافتراضي بعرض النطاق القريب (260 متر)" } },

    // Minimap (Top)
    { "MAP_TITLE", { "Island Map", "岛屿地图", "섬 지도", "Mapa de la Isla", "Inselkarte", "Carte de l'Île", "خريطة الجزيرة" } },
    { "MAP_SUBTITLE_FMT", { "Recruitable %d · Camps %d · Portals %d", "可招募 %d · 营地 %d · 传送门 %d", "고용 가능 %d · 캠프 %d · 포털 %d", "Reclutables %d · Campamentos %d · Portales %d", "Anwerbbar %d · Lager %d · Portale %d", "Recrutables %d · Camps %d · Portails %d", "قابلون للتجنيد: %d · المخيمات: %d · البوابات: %d" } },
    { "MAP_NEARBY", { "Nearby", "附近", "근처", "Cercano", "In der Nähe", "À Proximité", "النطاق القريب" } },
    { "MAP_FULL", { "Full Island", "全岛", "섬 전체", "Toda la Isla", "Ganze Insel", "Toute l'Île", "كامل الجزيرة" } },
    { "MAP_FLT_ALL", { "All", "全部", "전체", "Todo", "Alle", "Tout", "الكل" } },
    { "MAP_FLT_CAMPS", { "Camps", "营地", "캠프", "Camps", "Lager", "Camps", "المخيمات" } },
    { "MAP_FLT_MOUNTS", { "Mounts", "坐骑", "탈것", "Monturas", "Reittiere", "Montures", "الخيول" } },
    { "MAP_FLT_SPECIAL", { "Shrines/Chests", "神像/宝箱", "신단/상자", "Altares/Cofres", "Schreine/Truhen", "Autels/Coffres", "الأضرحة والصناديق" } },
    { "MAP_FLT_DEFENSE", { "Defense", "城防/建筑", "방어/건물", "Defensa", "Verteidigung", "Défense", "الدفاعات" } },
    { "MAP_FLT_THREATS", { "Portals", "传送门", "포털", "Portales", "Portale", "Portails", "البوابات" } },
    { "MAP_HOVER_FMT", { "%s  ·  X=%.0f  ·  %.0fm %s  ·  Hold or Double-Click to Teleport", "%s  ·  X=%.0f  ·  %s %.0f米  ·  长按或双击瞬间传送", "%s  ·  X=%.0f  ·  %s %.0fm  ·  길게 누르거나 더블클릭하여 순간이동", "%s  ·  X=%.0f  ·  %.0fm %s  ·  Mantener o Doble Clic para Teletransportar", "%s  ·  X=%.0f  ·  %.0fm %s  ·  Halten oder Doppelklick zum Teleportieren", "%s  ·  X=%.0f  ·  %.0fm %s  ·  Maintenir ou Double-Clic pour Téléporter", "%s · X=%.0f · %.0fm %s · استمر بالضغط أو انقر مرتين للانتقال" } },
    { "MAP_AXIS_FMT", { "X=%.0f  (%.0fm %s)  ·  Double-Click Axis to Teleport Here", "坐标 X=%.0f  (%s %.0f米)  ·  双击时间轴瞬间传送至此", "좌표 X=%.0f  (%s %.0fm)  ·  축을 더블클릭하여 이곳으로 순간이동", "X=%.0f  (%.0fm %s)  ·  Doble Clic en el Eje para Teletransportar", "X=%.0f  (%.0fm %s)  ·  Doppelklick auf Achse zum Teleportieren", "X=%.0f  (%.0fm %s)  ·  Double-Clic sur l'Axe pour Téléporter", "X=%.0f (%.0fm %s) · انقر مرتين للانتقال هنا" } },
    { "MAP_DIR_WEST", { "West", "西侧", "서쪽", "Oeste", "West", "Ouest", "غرباً" } },
    { "MAP_DIR_EAST", { "East", "东侧", "동쪽", "Este", "Ost", "Est", "شرقاً" } },
    { "MAP_CROWDED_FMT", { "%d crowded labels · Switch to nearby view", "%d 处名称密集 · 切换附近查看", "밀집 지표 %d개 · 근처 뷰로 전환", "%d etiquetas densas · Cambiar a vista cercana", "%d dichte Beschriftungen · Zur Nahansicht wechseln", "%d étiquettes denses · Passer en vue rapprochée", "%d تسميات متقاربة · انتقل إلى العرض القريب" } },
    { "MAP_TPORT_FMT", { "Teleport · %.1fs · Release to cancel", "传送 · %.1f 秒 · 松开取消", "순간이동 · %.1f초 · 놓으면 취소", "Teletransporte · %.1fs · Suelta para cancelar", "Teleportieren · %.1fs · Loslassen zum Abbrechen", "Téléportation · %.1fs · Relâcher pour annuler", "انتقال فوري · %.1fs · ارفع الضغط للإلغاء" } },
    { "LBL_MENU_KEY", { "Menu Hotkey", "呼出菜单热键", "메뉴 단축키", "Tecla de Menú", "Menütaste", "Touche Menu", "مفتاح فتح القائمة" } },
    { "LBL_DROP_COIN_KEY", { "Drop Coins Hotkey", "丢金币热键", "동전 드롭 단축키", "Tecla Soltar Monedas", "Münzen-Abwurftaste", "Touche Lâcher Pièces", "مفتاح إسقاط العملات" } },
    { "LBL_DROP_GEM_KEY", { "Drop Gems Hotkey", "丢宝石热键", "보석 드롭 단축키", "Tecla Soltar Gemas", "Edelstein-Abwurftaste", "Touche Lâcher Gemmes", "مفتاح إسقاط الجواهر" } },
    { "LBL_CUT_TREES_KEY", { "Cut Selected Trees Hotkey", "砍伐已标记树木热键", "선택 나무 벌목 단축키", "Tecla Talar Árboles Marcados", "Taste Markierte Bäume fällen", "Touche Couper Arbres Marqués", "مفتاح قطع الأشجار المحددة" } },
    { "LBL_AUTO_CHOP_KEY", { "Auto-Chop Trees Toggle Hotkey", "自动瞬砍树木开关热键", "자동 벌목 토글 단축키", "Tecla Alternar Auto-Tala", "Taste Auto-Fällen umschalten", "Touche Basculer Coupe Auto", "مفتاح تبديل القطع التلقائي للأشجار" } },
    { "SEC_QUICK_TELEPORT", { "Quick Teleport", "快捷传送", "빠른 순간이동", "Teletransporte Rápido", "Schnellreise", "Téléportation Rapide", "الانتقال السريع" } },
    { "BTN_TP_CAMPFIRE", { "Town Center / Campfire", "城镇中心 / 篝火", "마을 중심 / 모닥불", "Centro / Hoguera", "Stadtzentrum / Lagerfeuer", "Centre-Ville / Feu de Camp", "وسط المدينة / النار" } },
    { "BTN_TP_FARMLAND", { "Farmland (Cycle)", "农田 (循环切换)", "농경지 (순환)", "Granja (Ciclar)", "Bauernhof (Wechseln)", "Ferme (Suivante)", "المزارع (تبديل)" } },
    { "BTN_TP_LEFT_WALL", { "Leftmost Wall", "最左侧城墙", "가장 왼쪽 성벽", "Muro Más Izquierdo", "Linkeste Mauer", "Mur le Plus à Gauche", "أقصى جدار يساراً" } },
    { "BTN_TP_RIGHT_WALL", { "Rightmost Wall", "最右侧城墙", "가장 오른쪽 성벽", "Muro Más Derecho", "Rechteste Mauer", "Mur le Plus à Droite", "أقصى جدار يميناً" } },
    { "CHK_ALWAYS_SHOW_CURSOR", { "Always Show Mouse Cursor", "始终显示鼠标指针 (直接操作地图)", "마우스 커서 항상 표시", "Mostrar Cursor Siempre", "Mauszeiger immer anzeigen", "Toujours Afficher le Curseur", "إظهار مؤشر الفأرة دائماً" } },
    { "LBL_BUY_ARCHER_KEY", { "Remote Buy: Archer Hotkey", "远程购买: 弓箭手热键", "원격 구매: 궁수 단축키", "Compra Remota: Arquero", "Fernkauf: Bogenschütze", "Achat à Distance: Archer", "شراء عن بُعد: رامي السهام" } },
    { "LBL_BUY_WORKER_KEY", { "Remote Buy: Worker Hotkey", "远程购买: 工人热键", "원격 구매: 일꾼 단축키", "Compra Remota: Constructor", "Fernkauf: Baumeister", "Achat à Distance: Ouvrier", "شراء عن بُعد: عامل البناء" } },
    { "LBL_BUY_FARMER_KEY", { "Remote Buy: Farmer Hotkey", "远程购买: 农民热键", "원격 구매: 농부 단축키", "Compra Remota: Granjero", "Fernkauf: Bauer", "Achat à Distance: Fermier", "شراء عن بُعد: مزارع" } },
    { "LBL_BUY_PIKE_KEY", { "Remote Buy: Pike / Ninja Hotkey", "远程购买: 长矛/忍者/标枪热键", "원격 구매: 창병/닌자 단축키", "Compra Remota: Piquero / Ninja", "Fernkauf: Pikenier / Ninja", "Achat à Distance: Piquier / Ninja", "شراء عن بُعد: حامل الرمح" } },
    { "LBL_BUY_BARREL_KEY", { "Remote Buy: Fire Barrel Hotkey", "远程购买: 爆炸桶热键", "원격 구매: 화염통 단축키", "Compra Remota: Barril Explosivo", "Fernkauf: Feuerfass", "Achat à Distance: Baril Explosif", "شراء عن بُعد: برميل متفجر" } },
    { "LBL_BUY_KNIGHT_KEY", { "Remote Buy: Knight Banner Hotkey", "远程购买: 骑士旗帜热键", "원격 구매: 기사 깃발 단축키", "Compra Remota: Estandarte Caballero", "Fernkauf: Ritterbanner", "Achat à Distance: Bannière Chevalier", "شراء عن بُعد: راية الفارس" } },
    { "LBL_BUY_SWORD_KEY", { "Remote Buy: Iron Sword Hotkey", "远程购买: 铁剑热键", "원격 구매: 철검 단축키", "Compra Remota: Espada de Hierro", "Fernkauf: Eisenschwert", "Achat à Distance: Épée de Fer", "شراء عن بُعد: سيف حديدي" } },
    { "LBL_BOULDER_KEY", { "Launch Boulder (Catapult) Hotkey", "发射投石巨石热键", "투석기 바위 발사 단축키", "Atajo Lanzar Roca (Catapulta)", "Katapult-Fels Taste", "Raccourci Lancer Rocher", "مفتاح إطلاق صخرة المنجنيق" } },
    { "SEC_RA", { "Staff of Ra (Pharaoh Lands)", "拉之权杖 (法老之地)", "라의 지팡이 (파라오의 땅)", "Báculo de Ra (Tierra del Faraón)", "Stab des Ra (Pharaonenland)", "Bâton de Râ (Terres du Pharaon)", "عصا رع (أرض الفراعنة)" } },
    { "SLD_RA_BEAMS", { "Solar Beams Fired", "太阳光束数量", "태양 광선 수", "Rayos Solares", "Sonnenstrahlen", "Rayons Solaires", "عدد أشعة الشمس" } },
    { "SLD_RA_RANGE", { "Staff of Ra Range", "权杖攻击范围", "라의 지팡이 사거리", "Alcance de Ra", "Reichweite (Ra)", "Portée (Râ)", "مدى عصا رع" } },
    { "SLD_RA_DMG", { "Staff of Ra Damage", "权杖伤害倍率", "라의 지팡이 피해량", "Daño de Ra", "Schaden (Ra)", "Dégâts (Râ)", "ضرر عصا رع" } },
    { "SLD_RA_COOLDOWN", { "Staff of Ra Cooldown", "权杖冷却倍率", "라의 지팡이 쿨다운", "Recarga de Ra", "Abklingzeit (Ra)", "Recharge (Râ)", "انتظار عصا رع" } },
    { "CHK_AUTO_GALLOP", { "Auto-Gallop While Moving", "移动时自动疾驰 (无需按Shift)", "이동 시 자동 질주 (Shift 불필요)", "Galope Automático al Moverse", "Auto-Galopp beim Bewegen", "Galop Auto en Mouvement", "عدو تلقائي أثناء الحركة" } },
    { "SLD_CAMP_MAX_VAGRANTS", { "Vagrant Camp Max Capacity", "游民营地最大人数", "난민 캠프 최대 수용 인원", "Capacidad Máx. de Campamento", "Max. Vagabunden pro Lager", "Capacité Max. des Camps", "الحد الأقصى لمخيم المتشردين" } },
    { "CHK_CATAPULT_FIRE_BARRELS", { "Catapult Fire Barrels Mode", "投石车火焰桶弹药模式", "투석기 화염통 탄약 모드", "Catapulta: Modo Barriles de Fuego", "Katapult: Feuerfass-Modus", "Catapulte: Mode Barils de Feu", "وضع براميل النار للمنجنيق" } },
    { "BTN_STOCK_FIRE_BARRELS", { "Load +5 Fire Barrels (All Catapults)", "为所有投石车装填 +5 火焰桶", "모든 투석기에 화염통 +5 적재", "Cargar +5 Barriles de Fuego", "+5 Feuerfässer laden (Alle Katapulte)", "Charger +5 Barils de Feu", "شحن +5 براميل نار (كل المنجنيقات)" } },
    { "SLD_KNIGHT_ARCHERS", { "Knight Archer Squad Limit", "骑士弓箭手小队上限", "기사 궁수 부대 한도", "Límite de Arqueros del Caballero", "Ritter-Bogenschützen-Limit", "Limite d'Archers du Chevalier", "حد رماة السهام للفارس" } },
    { "SLD_KNIGHT_COINS", { "Knight Coin Capacity", "骑士金币容量", "기사 동전 소지 한도", "Capacidad de Monedas del Caballero", "Ritter-Münzkapazität", "Capacité de Pièces du Chevalier", "سعة عملات الفارس" } },
    { "SLD_KNIGHT_HP", { "Knight Shield HP", "骑士护盾生命值", "기사 방패 체력", "Vida del Escudo del Caballero", "Ritter-Schild-LP", "PV du Bouclier du Chevalier", "نقاط درع الفارس" } },
    { "SLD_DROP_COIN_AMT", { "Drop Coins Burst Amount", "单次丢币数量", "동전 드롭 개수", "Cantidad Monedas", "Münzenanzahl", "Quantité Pièces", "كمية إسقاط العملات بالدفعة" } },
    { "SLD_DROP_GEM_AMT", { "Drop Gems Burst Amount", "单次丢宝石数量", "보석 드롭 개수", "Cantidad Gemas", "Edelsteinanzahl", "Quantité Gemmes", "كمية إسقاط الجواهر بالدفعة" } },

    // Kingdom Monitor HUD (Bottom Left)
    { "HUD_TITLE", { "Kingdom Monitor", "王国监控", "왕국 모니터", "Monitor del Reino", "Königreich-Monitor", "Moniteur du Royaume", "رصد ومراقبة المملكة" } },
    { "HUD_COINS_WORD", { "Coins", "金币", "코인", "Monedas", "Münzen", "Pièces", "العملات" } },
    { "HUD_GEMS_WORD", { "Gems", "宝石", "보석", "Gemas", "Edelsteine", "Gemmes", "الجواهر" } },
    { "LBL_ISLAND_WORD", { "Island", "岛屿", "섬", "Isla", "Insel", "Île", "الجزيرة" } },
    { "LBL_DAY_WORD", { "Day", "天数", "일", "Día", "Tag", "Jour", "اليوم" } },
    { "PHASE_DAY", { "Day", "白天", "낮", "Día", "Tag", "Jour", "نهار" } },
    { "PHASE_NIGHT", { "Night", "夜晚", "밤", "Noche", "Nacht", "Nuit", "ليل" } },
    { "PHASE_DUSK", { "Dusk", "黄昏", "황혼", "Atardecer", "Dämmerung", "Crépuscule", "غسق" } },
    { "PHASE_BLOOD_MOON", { "Blood Moon", "血月", "블러드문", "Luna de Sangre", "Blutmond", "Lune de Sang", "قمر الدم" } },
    { "HUD_BM_TONIGHT", { "Blood Moon TONIGHT", "今晚血月", "오늘 밤 블러드문", "Luna Roja HOY", "Blutmond HEUTE", "Lune Rouge CE SOIR", "قمر الدم الليلة" } },
    { "HUD_BM_IN_DAYS", { "Blood Moon: %dd", "血月: %d天", "블러드문: %d일", "Luna Roja: %dd", "Blutmond: %dT", "Lune Rouge: %dj", "قمر الدم: %d يوم" } },
    { "HUD_BAG_FMT", { "Pouch: %d / %d", "钱袋负荷: %d / %d", "지갑: %d / %d", "Monedero: %d / %d", "Beutel: %d / %d", "Bourse: %d / %d", "المحفظة: %d / %d" } },
    { "HUD_MOUNT_FMT", { "Mount %s · %s", "坐骑 %s · %s", "탈것 %s · %s", "Montura %s · %s", "Reittier %s · %s", "Monture %s · %s", "الحصان: %s · %s" } },
    { "HUD_MOUNT_NORMAL", { "Normal", "正常", "정상", "Normal", "Normal", "Normal", "طبيعي" } },
    { "HUD_MOUNT_FED", { "Well-Fed", "饱食", "포만감", "Alimentado", "Gefüttert", "Nourri", "ممتلئ الطاقة" } },
    { "HUD_MOUNT_TIRED", { "Tired", "疲惫", "지침", "Cansado", "Erschöpft", "Fatigué", "مجهد" } },
    { "MOUNT_REINDEER", { "Reindeer", "驯鹿", "순록", "Reno", "Rentier", "Renne", "رنة قطبية" } },
    { "MOUNT_CHARIOT", { "Sun Chariot", "太阳神战车", "태양 전차", "Carro del Sol", "Sonnenwagen", "Char du Soleil", "عربة الشمس" } },
    { "MOUNT_GOLEM", { "Golem", "岩石魔像", "골렘", "Gólem", "Golem", "Golem", "الغولم الصخري" } },
    { "HUD_TECH_FMT", { "Construction · %s", "建设科技 · %s", "건설 技术 · %s", "Construcción · %s", "Bau-Technik · %s", "Construction · %s", "البناء والتطوير · %s" } },
    { "HUD_STAMINA_FED_FMT", { "Stamina %.1f · Fed %.0fs", "耐力 %.1f · 饱食 %.0f 秒", "스태미나 %.1f · 포만감 %.0f초", "Estamina %.1f · Alimentado %.0fs", "Ausdauer %.1f · Gefüttert %.0fs", "Endurance %.1f · Nourri %.0fs", "الطاقة %.1f · إطعام %.0f ثانية" } },
    { "HUD_STAMINA_FMT", { "Stamina %.1f", "耐力 %.1f", "스태미나 %.1f", "Estamina %.1f", "Ausdauer %.1f", "Endurance %.1f", "الطاقة %.1f" } },
    { "HUD_TECH_IRON", { "Iron Tier Unlocked", "高阶铁器已解锁", "철기 테크 해금됨", "Nivel Hierro Desbloqueado", "Eisenstufe Freigeschaltet", "Niveau Fer Débloqué", "تم فتح العصر الحديدي" } },
    { "HUD_TECH_STONE", { "Stone Tier Unlocked", "中阶石器已解锁", "석기 테크 해금됨", "Nivel Piedra Desbloqueado", "Steinstufe Freigeschaltet", "Niveau Pierre Débloqué", "تم فتح العصر الحجري" } },
    { "HUD_TECH_WOOD", { "Wood Tier", "基础木质科技", "목재 기본 테크", "Nivel Madera", "Holzstufe", "Niveau Bois", "العصر الخشبي" } },
    { "HUD_COLLAPSE_BTN", { "F4 Collapse", "F4 收起", "F4 접기", "F4 Plegar", "F4 Einklappen", "F4 Replier", "F4 تصغير" } },
    { "ALERT_WEST_BREACH", { "[ ALERT ] Western defense has been BREACHED!", "[ 警报 ] 西侧防线已被突破！", "[ 경보 ] 서쪽 방어선이 돌파되었습니다!", "[ ALERTA ] ¡La defensa occidental ha sido ROTA!", "[ ALARM ] Westliche Verteidigung wurde DURCHBROCHEN!", "[ ALERTE ] La défense orientale a été FRANCHIE !", "[ إنذار ] تم اختراق الدفاعات الغربية!" } },
    { "ALERT_EAST_BREACH", { "[ ALERT ] Eastern defense has been BREACHED!", "[ 警报 ] 东侧防线已被突破！", "[ 경보 ] 동쪽 방어선이 돌파되었습니다!", "[ ALERTA ] ¡La defensa oriental ha sido ROTA!", "[ ALARM ] Östliche Verteidigung wurde DURCHBROCHEN!", "[ ALERTE ] La défense orientale a été FRANCHIE !", "[ إنذار ] تم اختراق الدفاعات الشرقية!" } },
    { "ALERT_GREED_APPROACH", { "[ ALERT ] Greed wave approaching (~%.0fm)", "[ 警报 ] 贪婪怪物群正在逼近 (约 %.0f 米)", "[ 경보 ] 그리드 무리가 접근 중입니다 (약 %.0fm)", "[ ALERTA ] ¡Oleada Greed acercándose (~%.0fm)!", "[ ALARM ] Greed-Welle nähert sich (~%.0fm)!", "[ ALERTE ] Vague de Greed en approche (~%.0fm) !", "[ تحذير ] موجة طمع تقترب (~%.0f متر)" } },
    { "RADAR_CLUSTER_FMT", { "Cluster #%d: %d Enemies at X=%.1f (%.1fm away, Heading: %s)", "敌群 #%d: %d 敌人于 X=%.1f (相距 %.1f 米, 走向: %s)", "무리 #%d: 적 %d마리, X=%.1f (%.1fm 거리, 이동방향: %s)", "Grupo #%d: %d Enemigos en X=%.1f (a %.1fm, Rumbo: %s)", "Gruppe #%d: %d Feinde bei X=%.1f (%.1fm entfernt, Richtung: %s)", "Groupe #%d : %d Ennemis en X=%.1f (à %.1fm, Direction : %s)", "حشد #%d: %d عدو عند X=%.1f (على بعد %.1fم، الاتجاه: %s)" } },

    // Stamina Bar Styles & Positions
    { "STAM_STYLE_MODERN", { "Modern Solid", "现代纯色", "모던 솔리드", "Sólido Moderno", "Modern Solide", "Solide Moderne", "شريط حديث مصمت" } },
    { "STAM_STYLE_STRIPED", { "Striped Gradient", "条纹渐变", "줄무늬 그라데이션", "Degradado Rayado", "Gestreifter Verlauf", "Dégradé Rayé", "مخطط متدرج" } },
    { "STAM_STYLE_CLASSIC", { "Classic Dots", "经典点阵", "클래식 도트", "Puntos Clásicos", "Klassische Punkte", "Points Classiques", "نقاط كلاسيكية" } },
    { "STAM_STYLE_MINIMAL", { "Minimal", "简约像素", "미니멀", "Mínimo", "Minimal", "Minimal", "مبسط أنيق" } },
    { "STAM_STYLE_RPG", { "RPG", "角色扮演", "RPG", "RPG", "RPG", "RPG", "نمط ألعاب الآربيجي" } },
    { "STAM_STYLE_RETRO", { "Retro", "复古点阵", "레트로", "Retro", "Retro", "Rétro", "كلاسيكي ريترو" } },
    { "STAM_STYLE_DUAL", { "Dual", "双层经典", "듀얼", "Dual", "Dual", "Double", "شريط مزدوج" } },
    { "STAM_POS_UNDER", { "Under Steed", "坐骑下方", "탈것 아래", "Bajo la Montura", "Unter dem Reittier", "Sous la Monture", "تحت الحصان مباشرة" } },
    { "STAM_POS_BOTTOM", { "Bottom (HUD)", "屏幕底部 (HUD)", "화면 하단 (HUD)", "Inferior (HUD)", "Unten (HUD)", "Bas (HUD)", "أسفل الشاشة (الواجهة)" } },
    { "STAM_POS_TOPLEFT", { "Top-Left (HUD)", "左上角 (HUD)", "좌측 상단 (HUD)", "Superior Izq. (HUD)", "Oben Links (HUD)", "Haut Gauche (HUD)", "أعلى اليسار (الواجهة)" } },
    { "STAM_POS_TOPRIGHT", { "Top-Right (HUD)", "右上角 (HUD)", "우측 상단 (HUD)", "Superior Der. (HUD)", "Oben Rechts (HUD)", "Haut Droite (HUD)", "أعلى اليمين (الواجهة)" } },

    // Additional UI & Tactical Alerts
    { "BTN_CLEAR_LOGS", { "Clear Logs", "清空日志", "로그 지우기", "Borrar Registros", "Protokoll Löschen", "Effacer les Journaux", "مسح السجلات" } },
    { "BTN_COPY_LOGS", { "Copy All to Clipboard", "复制全部到剪贴板", "클립보드에 전체 복사", "Copiar Todo al Portapapeles", "Alles in Zwischenablage Kopieren", "Tout Copier dans le Presse-papiers", "نسخ الكل إلى الحافظة" } },
    { "BTN_OPEN_LOG_FILE", { "Open Log File", "打开日志文件", "로그 파일 열기", "Abrir Archivo de Registro", "Protokolldatei Öffnen", "Ouvrir le Fichier Journal", "فتح ملف السجل" } },
    { "CAT_CASTLE", { "Castle", "城堡", "성", "Castillo", "Burg", "Château", "قلعة المملكة" } },

    // v0.4.3 / v0.4.4 New Features: Top-Center HUD, Banker Vault, Squad Rally, Wall/Boat/Forest QoL, Toasts
    { "CHK_TOP_BAR_HUD", { "Show Top-Center Status Bar (Time / Coins / Bank / Gems)", "显示顶部居中状态栏 (时间/金币/国库/宝石)", "상단 중앙 상태 표시줄 표시 (시간/코인/은행/보석)", "Mostrar Barra Superior Central (Hora/Monedas/Banco/Gemas)", "Obere Statusleiste anzeigen (Zeit/Münzen/Bank/Edelsteine)", "Afficher la Barre d'État Supérieure (Heure/Pièces/Banque/Gemmes)", "إظهار شريط الحالة العلوي (الوقت / العملات / الخزينة / الجواهر)" } },
    { "HUD_BANK_WORD", { "Bank", "国库", "은행", "Banco", "Bank", "Banque", "الخزينة" } },
    { "SEC_BANKER_VAULT", { "Banker Vault & Coin Management", "税务官金库与金币管理", "은행원 금고 및 코인 관리", "Bóveda del Banquero y Monedas", "Bankier-Tresor & Münzverwaltung", "Coffre du Banquier et Gestion des Pièces", "خزينة البنك وإدارة العملات" } },
    { "LBL_BANK_LOCKED", { "Bank Vault Locked (Requires Castle Upgrade)", "金库未解锁（需要升级城堡）", "은행 금고 잠김 (성 업그레이드 필요)", "Bóveda Bloqueada (Requiere Mejorar Castillo)", "Banktresor Gesperrt (Burg-Upgrade erforderlich)", "Coffre Verrouillé (Amélioration requise)", "خزينة البنك مقفلة (تتطلب ترقية القلعة)" } },
    { "LBL_BANK_BALANCE", { "Bank Vault Balance", "当前金库储蓄", "현재 은행 잔고", "Saldo de la Bóveda", "Tresor-Guthaben", "Solde du Coffre", "رصيد خزينة البنك" } },
    { "BTN_BANK_DEPOSIT", { "Deposit +10 Coins", "存入 +10 金币", "코인 +10 예금", "Depositar +10 Monedas", "+10 Münzen Einzahlen", "Déposer +10 Pièces", "إيداع +10 عملات" } },
    { "BTN_BANK_WITHDRAW", { "Withdraw +10 Coins", "取出 +10 金币", "코인 +10 출금", "Retirar +10 Monedas", "+10 Münzen Abheben", "Retirer +10 Pièces", "سحب 10 عملات" } },
    { "BTN_SWEEP_COINS", { "Sweep Ground Coins to Bank", "一键收集全图散落金币入库", "바닥의 코인을 은행으로 회수", "Recoger Monedas del Suelo al Banco", "Bodenmünzen in die Bank fegen", "Ramasser les Pièces au Sol vers la Banque", "جمع العملات الأرضية إلى الخزينة" } },
    { "CHK_AUTO_BANK_OVERFLOW", { "Auto-Bank Purse Overflow Coins", "钱袋满溢金币自动存入金库", "지갑 초과 코인 자동 은행 예금", "Auto-Depositar Exceso de Monedas al Banco", "Beutel-Überschuss automatisch einzahlen", "Dépôt Auto du Surplus de la Bourse en Banque", "إيداع فائض المحفظة تلقائياً في الخزينة" } },
    { "CHK_AUTO_SWEEP_COINS", { "Auto-Sweep Ground Coins to Bank", "自动收集地面散落金币存入金库", "바닥의 코인 자동 은행 회수", "Auto-Recoger Monedas del Suelo al Banco", "Bodenmünzen automatisch in die Bank fegen", "Ramassage Auto des Pièces au Sol vers la Banque", "جمع العملات الملقاة على الأرض تلقائياً إلى الخزينة" } },
    { "BTN_DROP_PIKE", { "Drop Pike", "投掷长矛", "장창 드롭", "Soltar Pica", "Pike fallen lassen", "Lâcher Pique", "إسقاط رمح" } },
    { "BTN_DROP_KATANA", { "Drop Katana", "投掷武士刀", "카타나 드롭", "Soltar Katana", "Katana fallen lassen", "Lâcher Katana", "إسقاط سيف كاتانا" } },
    { "BTN_DROP_SCYTHE", { "Drop Scythe (Farmer)", "投掷镰刀 (农夫)", "낫 드롭 (농부)", "Soltar Guadaña (Granjero)", "Sense fallen lassen (Bauer)", "Lâcher Faux (Fermier)", "إسقاط منجل (مزارع)" } },
    { "BTN_DROP_JAVELIN", { "Drop Javelin (Pharaoh)", "投掷标枪 (法老)", "투창 드롭 (파라오)", "Soltar Jabalina (Faraón)", "Speer fallen lassen (Pharao)", "Lâcher Javelot (Pharaon)", "إسقاط رمح الصيد (الفراعنة)" } },
    { "BTN_DROP_PAPYRUS", { "Drop Papyrus Scroll (Pharaoh)", "投掷莎草纸卷轴 (法老)", "파피루스 드롭 (파라오)", "Soltar Papiro (Faraón)", "Papyrus fallen lassen (Pharao)", "Lâcher Papyrus (Pharaon)", "إسقاط لفافة البردي (الفراعنة)" } },
    { "SEC_SQUAD_RALLY", { "Knight Squad Tactical Transfer", "骑士小队防线调遣", "기사 분대 전술 배치", "Transferencia Táctica de Escuadrones", "Rittertrupp-Verlegung", "Transfert Tactique d'Escouades", "الانتشار التكتيكي لفرق الفرسان" } },
    { "BTN_SQUAD_L2R", { "Send Left Squad -> Right", "调遣西侧小队 -> 支援东侧", "서쪽 분대 -> 동쪽 이동", "Enviar Escuadrón Izq. -> Der.", "Linker Trupp -> Rechts", "Envoyer Escouade Gauche -> Droite", "إرسال الفرقة (من اليسار إلى اليمين)" } },
    { "BTN_SQUAD_R2L", { "Send Right Squad -> Left", "调遣东侧小队 -> 支援西侧", "동쪽 분대 -> 서쪽 이동", "Enviar Escuadrón Der. -> Izq.", "Rechter Trupp -> Links", "Envoyer Escouade Droite -> Gauche", "إرسال الفرقة (من اليمين إلى اليسار)" } },
    { "BTN_REPAIR_WALLS", { "Repair All Walls", "一键修复全部城墙", "모든 성벽 수리", "Reparar Todos los Muros", "Alle Mauern reparieren", "Réparer Tous les Murs", "إصلاح جميع الأسوار" } },
    { "BTN_COMPLETE_BOAT", { "Complete & Launch Boat", "一键造船并下水启航", "배 건조 완료 및 출항", "Completar y Lanzar Barco", "Boot fertigstellen & starten", "Terminer et Lancer le Bateau", "إكمال وتدشين القارب في الماء" } },
    { "BTN_CLEAR_FOREST", { "Clear Forest Near Walls (Safe)", "安全清理城墙外围森林 (保护营地)", "성벽 주변 숲 안전 벌목 (캠프 보호)", "Talar Bosque Cerca de Muros (Seguro)", "Wald nahe Mauern roden (Sicher)", "Déboiser Près des Murs (Sûr)", "قطع الأشجار قرب الأسوار (حماية المخيمات)" } },
    { "BTN_CUT_SELECTED_TREES", { "Cut Selected / Marked Trees", "立即砍伐已标记树木", "선택/표시된 나무 즉시 벌목", "Talar Árboles Marcados", "Markierte Bäume sofort fällen", "Couper les Arbres Marqués", "قطع الأشجار المحددة فوراً" } },
    { "CHK_AUTO_CHOP_TREES", { "Auto-Chop Selected Trees", "标记树木自动瞬砍", "나무 표시 시 자동 즉시 벌목", "Auto-Talar Árboles Marcados", "Markierte Bäume auto-fällen", "Coupe Auto des Arbres Marqués", "القطع التلقائي للأشجار عند تحديدها" } },
    { "CHK_MARK_ANY_TREE", { "Mark Any Interior Tree", "可标记森林内部任意树木", "숲 내부 아무 나무나 표시 가능", "Marcar Cualquier Árbol Interior", "Beliebige Innenbäume markieren", "Marquer Tout Arbre Intérieur", "تحديد أي شجرة داخل الغابة" } },
    { "MAP_CTX_TELEPORT", { "Teleport Here", "瞬间传送至此", "이곳으로 순간이동", "Teletransportarse Aquí", "Hierher teleportieren", "Se Téléporter Ici", "انتقال فوري إلى هنا" } },
    { "MAP_CTX_SUMMON_MOUNT", { "Summon Mount Here", "召唤此坐骑到身边", "이 탈것을 소환", "Invocar Montura Aquí", "Reittier hierher rufen", "Invoquer cette Monture", "استدعاء المطية هنا" } },
    { "MAP_CTX_SQUAD_ASSAULT", { "Rally Squad to Frontier", "集结骑士队至该侧前线", "이쪽 전선으로 기사단 집결", "Reunir Escuadrón en Frontera", "Trupp zur Front sammeln", "Rallier l'Escouade au Front", "توجيه فرقة الفرسان للجبهة" } },
    { "BTN_SQUAD_RESET", { "Balance / Reset Squads", "重置/均衡分配骑士队", "기사단 균형 / 초기화", "Equilibrar / Reiniciar Escuadrones", "Trupps ausgleichen / zurücksetzen", "Équilibrer / Réinitialiser Escouades", "إعادة توازن وتوزيع الفرسان" } },
    { "CHK_12H_CLOCK", { "12-Hour Clock (AM/PM)", "12小时制时钟 (AM/PM)", "12시간제 시계 (AM/PM)", "Reloj de 12 Horas (AM/PM)", "12-Stunden-Uhr (AM/PM)", "Horloge 12 Heures (AM/PM)", "نظام 12 ساعة (ص/م)" } },
    { "SLD_DAY_TIME_SCALE", { "Day Time Scale", "昼夜流逝倍率", "하루 시간 배속", "Escala de Tiempo del Día", "Tageszeit-Geschwindigkeit", "Vitesse du Cycle Jour/Nuit", "سرعة مرور اليوم" } },
    { "CHK_PERF_MODE", { "Performance Mode (Trim Off-Screen FX)", "性能模式 (暂停屏幕外粒子特效)", "성능 모드 (화면 밖 이펙트 절감)", "Modo Rendimiento (Reducir FX fuera de pantalla)", "Leistungsmodus (Off-Screen-FX reduzieren)", "Mode Performance (Réduire FX hors écran)", "وضع الأداء (تقليل مؤثرات خارج الشاشة)" } },
    { "BTN_UNMARK_TREES", { "Unmark Trees & Refund", "取消标记树木并退币", "나무 표시 취소 및 환불", "Desmarcar Árboles y Reembolsar", "Bäume abwählen & erstatten", "Annuler Marquage Arbres & Rembourser", "إلغاء تحديد الأشجار واسترداد العملات" } },
    { "TOAST_UNMARK_TREES_FMT", { "Unmarked %d trees (+%d coins refunded)", "已取消标记 %d 棵树 (退还 +%d 金币)", "나무 %d그루 표시 취소 (+%d 코인 환불)", "%d árboles desmarcados (+%d monedas reembolsadas)", "%d Bäume abgewählt (+%d Münzen erstattet)", "%d arbres démarqués (+%d pièces remboursées)", "تم إلغاء تحديد %d شجرة (+%d عملة مستردة)" } },
    { "TOAST_UNMARK_TREES_NONE", { "No marked trees found to unmark", "没有找到已标记的树木", "취소할 표시된 나무가 없습니다", "No se encontraron árboles marcados", "Keine markierten Bäume gefunden", "Aucun arbre marqué trouvé", "لا توجد أشجار محددة لإلغائها" } },
    { "BTN_CANCEL_BUILD", { "Cancel Construction & Refund", "取消建造并退币", "건설 취소 및 환불", "Cancelar Construcción y Reembolsar", "Bau abbrechen & erstatten", "Annuler Construction & Rembourser", "إلغاء البناء واسترداد العملات" } },
    { "TOAST_CANCEL_BUILD_FMT", { "Canceled construction (+%d coins refunded)", "已取消建造 (退还 +%d 金币)", "건설 취소 (+%d 코인 환불)", "Construcción cancelada (+%d monedas reembolsadas)", "Bau abgebrochen (+%d Münzen erstattet)", "Construction annulée (+%d pièces remboursées)", "تم إلغاء البناء (+%d عملة مستردة)" } },
    { "TOAST_CANCEL_BUILD_NONE", { "No cancelable construction nearby (stand within 18m)", "附近没有可取消的在建建筑 (请靠近18米内)", "근처에 취소할 건설 중인 건물이 없습니다 (18m 이내)", "No hay construcción cancelable cerca (acércate a 18m)", "Kein abbrechbarer Bau in der Nähe (innerhalb 18m)", "Aucune construction annulable à proximité (dans 18m)", "لا يوجد بناء قيد التنفيذ قريب لإلغائه (ضمن 18 متر)" } },
    { "TOAST_SUMMON_MOUNT_LOCKED", { "Mount is locked — pay gems/coins at its spawn first!", "该坐骑尚未解锁 — 请先在其刷新点支付宝石/金币！", "잠긴 탈것입니다 — 먼저 스폰 위치에서 보석/코인을 지불하세요!", "¡Montura bloqueada — paga gemas/monedas en su lugar primero!", "Reittier gesperrt — bezahle zuerst Edelsteine/Münzen am Fundort!", "Monture verrouillée — payez d'abord les gemmes/pièces sur place !", "المطية مقفلة — ادفع الجواهر/العملات عند موقعها أولاً!" } },
    { "MAP_CTX_HINT", { "Right-Click for Quick Actions", "右键点击打开快捷操作", "우클릭하여 빠른 작업 열기", "Clic Derecho para Acciones Rápidas", "Rechtsklick für Schnellaktionen", "Clic Droit pour Actions Rapides", "انقر بزر الفأرة الأيمن للإجراءات السريعة" } },
    { "TOAST_RECRUIT_FMT", { "Recruited %d vagrants (Dropped %d coins)", "已向 %d 名流民投掷招募金币", "부랑자 %d명 고용 (코인 %d개 드롭)", "Reclutados %d vagabundos (%d monedas)", "%d Landstreicher angeworben (%d Münzen)", "%d vagabonds recrutés (%d pièces)", "تم تجنيد %d من المتشردين (تم إسقاط %d عملة)" } },
    { "TOAST_RECRUIT_NONE", { "No recruitable vagrants found on island", "当前岛屿没有可招募的流民", "섬에 고용 가능한 부랑자가 없습니다", "No hay vagabundos reclutables en la isla", "Keine anwerbbaren Landstreicher gefunden", "Aucun vagabond recrutable sur l'île", "لا يوجد متشردون متاحون للتجنيد في الجزيرة" } },
    { "TOAST_DROP_TOOL_FMT", { "Dropped %d x %s for citizens", "已为平民投掷 %d 件 [%s]", "시민에게 %d개 [%s] 드롭 완료", "Soltado %d x %s para ciudadanos", "%d x %s für Bürger abgeworfen", "%d x %s lâchés pour les citoyens", "تم إسقاط %d x %s للمواطنين" } },
    { "TOAST_BANK_DEPOSIT_FMT", { "Deposited +%d coins into Bank Vault (Total: %d)", "已向国库金库存入 +%d 枚金币 (总计: %d)", "은행 금고에 +%d 코인 예금 (합계: %d)", "Depositadas +%d monedas en el Banco (Total: %d)", "+%d Münzen eingezahlt (Gesamt: %d)", "+%d pièces déposées en Banque (Total : %d)", "تم إيداع +%d عملة في خزينة البنك (المجموع: %d)" } },
    { "TOAST_BANK_WITHDRAW_FMT", { "Withdrew %d coins from Bank Vault (Remaining: %d)", "已从国库金库取出 %d 枚金币 (剩余: %d)", "은행 금고에서 %d 코인 출금 (잔액: %d)", "Retiradas %d monedas del Banco (Restante: %d)", "%d Münzen abgehoben (Verbleibend: %d)", "%d pièces retirées de la Banque (Reste : %d)", "تم سحب %d عملة من خزينة البنك (المتبقي: %d)" } },
    { "TOAST_BANK_EMPTY", { "Bank Vault is empty or Banker not active", "国库金库余额不足或税务官未激活", "은행 잔고가 없거나 은행원이 없습니다", "La bóveda está vacía o sin banquero", "Tresor ist leer oder Bankier inaktiv", "Le coffre est vide ou banquier inactif", "خزينة البنك فارغة أو الصراف غير نشط" } },
    { "TOAST_BANK_LOCKED", { "Bank Vault is locked! Upgrade Castle to unlock the Banker", "金库尚未解锁！请先升级城堡以解锁税务官", "은행 금고가 잠겨 있습니다! 먼저 성을 업그레이드하세요", "¡El banco está bloqueado! Mejora el castillo primero", "Banktresor gesperrt! Zuerst Burg ausbauen", "Coffre verrouillé ! Améliorez d'abord le château", "خزينة البنك مقفلة! قم بترقية القلعة لفتح الصراف" } },
    { "TOAST_SWEEP_FMT", { "Swept %d ground coins into Bank Vault (Total: %d)", "已收集 %d 枚地面金币存入金库 (总计: %d)", "바닥 코인 %d개를 은행으로 회수 (합계: %d)", "Recogidas %d monedas del suelo al Banco (Total: %d)", "%d Bodenmünzen in die Bank gefegt (Gesamt: %d)", "%d pièces au sol ramassées vers la Banque (Total : %d)", "تم جمع %d عملة أرضية إلى الخزينة (المجموع: %d)" } },
    { "TOAST_SWEEP_NONE", { "No loose ground coins found to sweep", "地面上没有需要收集的散落金币", "회수할 바닥 코인이 없습니다", "No hay monedas sueltas en el suelo", "Keine losen Bodenmünzen gefunden", "Aucune pièce au sol à ramasser", "لا توجد عملات مبعثرة على الأرض لجمعها" } },
    { "TOAST_WALLS_FMT", { "Repaired %d defensive walls to full health", "已将 %d 座城墙修复至满血状态", "방어 성벽 %d개 완전 수리 완료", "Reparados %d muros defensivos al máximo", "%d Verteidigungsmauern vollständig repariert", "%d murs défensifs réparés au maximum", "تم إصلاح %d من الأسوار الدفاعية بالكامل" } },
    { "TOAST_BOAT_DONE", { "Boat construction completed and launched!", "船只已全部建造完成并成功下水！", "배 건조 완료 및 출항 성공!", "¡Barco completado y lanzado al agua!", "Boot fertiggestellt und zu Wasser gelassen!", "Construction du bateau terminée et mis à l'eau !", "تم إكمال بناء القارب وتدشينه في الماء بنجاح!" } },
    { "TOAST_BOAT_ALREADY", { "Boat is already completed and waiting in the water", "船只已在水中整备完毕随时可启航", "배가 이미 건조되어 바다에서 대기 중입니다", "El barco ya está completado y en el agua", "Boot ist bereits fertig und liegt im Wasser", "Le bateau est déjà terminé et prêt dans l'eau", "القارب مكتمل بالفعل وجاهز في الماء للرحيل" } },
    { "TOAST_BOAT_NONE", { "No boat wreck or wharf found on island", "当前岛屿未找到船只残骸或船坞", "현재 섬에서 난파선이나 선착장을 찾을 수 없습니다", "No se encontró naufragio o muelle en la isla", "Kein Schiffswrack oder Dock auf der Insel gefunden", "Aucune épave ou quai trouvé sur l'île", "لم يتم العثور على حطام قارب أو رصيف بحري في الجزيرة" } },
    { "TOAST_FOREST_FMT", { "Cleared %d trees near outer walls (Camps protected)", "已安全清理城墙外围 %d 棵树木 (营地已保护)", "성벽 주변 나무 %d그루 안전 벌목 완료", "Talados %d árboles cerca de los muros", "%d Bäume nahe den Außenmauern gerodet", "%d arbres abattus près des murs (Camps protégés)", "تم قطع %d شجرة قرب الأسوار الخارجية (المخيمات محمية)" } },
    { "TOAST_FOREST_NOWALL", { "No outer walls built yet! Build a wall first.", "尚未建造外城墙！请先建造城墙。", "외벽이 아직 건설되지 않았습니다! 먼저 성벽을 건설하세요.", "¡No hay muros exteriores construidos! Construye un muro primero.", "Noch keine Außenmauern gebaut! Baue zuerst eine Mauer.", "Aucun mur extérieur construit ! Construisez d'abord un mur.", "لم يتم بناء أسوار خارجية بعد! قم ببناء سور أولاً." } },
    { "TOAST_FOREST_LEFT_FMT", { "Cleared %d trees outside West wall (No East wall built)!", "已清理西侧外墙外 %d 棵树木（未建造东侧城墙）！", "서쪽 외벽 바깥 나무 %d그루 벌목 완료 (동쪽 성벽 없음)!", "¡Talados %d árboles fuera del muro oeste (Sin muro este)!", "%d Bäume vor der Westmauer gerodet (Keine Ostmauer gebaut)!", "%d arbres abattus devant le mur ouest (Pas de mur est) !", "تم قطع %d شجرة خارج السور الغربي (لا يوجد سور شرقي)!" } },
    { "TOAST_FOREST_RIGHT_FMT", { "Cleared %d trees outside East wall (No West wall built)!", "已清理东侧外墙外 %d 棵树木（未建造西侧城墙）！", "동쪽 외벽 바깥 나무 %d그루 벌목 완료 (서쪽 성벽 없음)!", "¡Talados %d árboles fuera del muro este (Sin muro oeste)!", "%d Bäume vor der Ostmauer gerodet (Keine Westmauer gebaut)!", "%d arbres abattus devant le mur est (Pas de mur ouest) !", "تم قطع %d شجرة خارج السور الشرقي (لا يوجد سور غربي)!" } },
    { "TOAST_FOREST_BOTH_FMT", { "Cleared %d trees outside West & East walls (Camps protected)!", "已清理东西两侧外墙外 %d 棵树木（营地已保护）！", "동서 양쪽 외벽 바깥 나무 %d그루 벌목 완료 (캠프 보호됨)!", "¡Talados %d árboles fuera de los muros este y oeste!", "%d Bäume vor West- und Ostmauer gerodet (Lager geschützt)!", "%d arbres abattus devant les murs est et ouest (Camps protégés) !", "تم قطع %d شجرة خارج السورين الشرقي والغربي (المخيمات محمية)!" } },
    { "TOAST_SQUAD_FMT", { "Transferred %d Knight Squad(s) to %s frontier", "已调遣 %d 支骑士小队前往%s防线", "기사 분대 %d개를 %s 전선으로 이동", "Transferidos %d escuadrones al frente %s", "%d Rittertrupp(s) an die %s-Front verlegt", "%d escouade(s) transférée(s) vers le front %s", "تم نقل %d فرقة فرسان إلى جبهة %s" } },
    { "TOAST_SQUAD_NONE", { "No available Knight Squad found on that side", "该侧防线没有可调遣的骑士小队", "해당 방향에 이동 가능한 기사 분대가 없습니다", "No hay escuadrones disponibles en ese lado", "Kein verfügbarer Rittertrupp auf dieser Seite", "Aucune escouade disponible de ce côté", "لا توجد فرق فرسان متاحة في هذا الجانب" } },
    { "TOAST_TOOL_BIOME_PIKE", { "Pikes are only available in Medieval, Dead Lands, Olympus, and Pharaoh campaigns", "长矛仅在中世纪、死亡之地、奥林匹斯和法老之地战役中可用", "장창은 중세, 데드 랜드, 올림포스, 파라오 캠페인에서만 사용 가능합니다", "Las picas solo están disponibles en Medieval, Dead Lands, Olimpo y Faraón", "Piken sind nur in Mittelalter, Dead Lands, Olymp und Pharao verfügbar", "Les piques ne sont disponibles que dans Médiéval, Dead Lands, Olympe et Pharaon", "الرماح متاحة فقط في العصور الوسطى والأراضي الميتة وأوليمبوس والفراعنة" } },
    { "TOAST_TOOL_BIOME_KATANA", { "Katanas (Ninjas) are only available in the Shogun campaign", "武士刀 (忍者) 仅在日本幕府战役中可用", "카타나(닌자)는 쇼군 캠페인에서만 사용 가능합니다", "Las katanas solo están disponibles en la campaña Shogun", "Katanas sind nur in der Shogun-Kampagne verfügbar", "Les katanas ne sont disponibles que dans la campagne Shogun", "سيوف الكاتانا (النينجا) متاحة فقط في حملة الشوغون" } },
    { "TOAST_TOOL_BIOME_JAVELIN", { "Javelins are only available in Pharaoh Lands campaign", "标枪仅在法老之地战役中可用", "투창은 파라오의 땅 캠페인에서만 사용 가능합니다", "Las jabalinas solo están disponibles en Tierras del Faraón", "Speere sind nur in Pharaoh Lands verfügbar", "Les javelots ne sont disponibles que dans Pharaon", "الرماح (جافيلين) متاحة فقط في حملة أراضي الفراعنة" } },
    { "TOAST_TOOL_BIOME_PAPYRUS", { "Papyrus Scrolls are only available in Pharaoh Lands campaign", "莎草纸卷轴仅在法老之地战役中可用", "파피루스 두루마리는 파라오의 땅 캠페인에서만 사용 가능합니다", "Los papiros solo están disponibles en Tierras del Faraón", "Papyrusrollen sind nur in Pharaoh Lands verfügbar", "Les rouleaux de papyrus ne sont disponibles que dans Pharaon", "لفافات البردي متاحة فقط في حملة أراضي الفراعنة" } },
    { "TOAST_ALL_HAVE_PAPYRUS", { "All active builders and farmers already have Papyrus Scrolls", "所有在岗工匠与农夫均已装备莎草纸卷轴", "모든 일꾼과 농부가 이미 파피루스를 보유하고 있습니다", "Todos los constructores y granjeros ya tienen papiros", "Alle Arbeiter und Bauern besitzen bereits Papyrus", "Tous les bâtisseurs et fermiers ont déjà du papyrus", "جميع العمال والمزارعين لديهم لفافات بردي بالفعل" } },
    { "TOAST_NO_ARTISAN_TARGETS", { "No builders or farmers available for Papyrus Scrolls", "当前没有可接收莎草纸卷轴的工匠或农夫", "파피루스를 받을 일꾼이나 농부가 없습니다", "No hay constructores o granjeros disponibles", "Keine Arbeiter oder Bauern verfügbar", "Aucun bâtisseur ou fermier disponible", "لا يوجد عمال أو مزارعون متاحون للفافة البردي" } },
    { "TOAST_CUT_SELECTED_FMT", { "Felled %d marked / selected trees!", "已立即砍伐 %d 棵已标记树木！", "선택된 나무 %d그루를 즉시 벌목했습니다!", "¡Talados %d árboles marcados!", "%d markierte Bäume gefällt!", "%d arbres marqués abattus !", "تم قطع %d شجرة محددة فوراً!" } },
    { "TOAST_CUT_SELECTED_NONE", { "No marked or selected trees found to cut", "未找到任何已标记或选中砍伐的树木", "벌목할 선택/표시된 나무가 없습니다", "No se encontraron árboles marcados", "Keine markierten Bäume gefunden", "Aucun arbre marqué trouvé", "لا توجد أشجار محددة للقطع" } },
    { "TOAST_NO_PEASANTS", { "No unemployed citizens available to equip %s", "当前没有无业平民可装备 %s", "장비를 장착할 실업 시민이 없습니다: %s", "No hay ciudadanos disponibles para equipar %s", "Keine arbeitslosen Bürger für %s verfügbar", "Aucun citoyen sans emploi disponible pour %s", "لا يوجد مواطنون عاطلون متاحون لتجهيز %s" } },
    { "TOAST_PURSE_EMPTY", { "Cannot deposit: Monarch coin purse is empty (0 coins)", "无法存入：君主钱袋中没有金币 (0 金币)", "예금 불가: 지갑이 비어 있습니다 (0 코인)", "No se puede depositar: la bolsa está vacía (0 monedas)", "Kann nicht einzahlen: Beutel ist leer (0 Münzen)", "Impossible de déposer : la bourse est vide (0 pièce)", "تعذر الإيداع: محفظة الحاكم فارغة (0 عملات)" } },
    { "CHK_HYPER_BUILDERS", { "Hyper Builders", "超级工匠", "슈퍼 일꾼", "Constructores Rápidos", "Hyper-Baumeister", "Bâtisseurs Rapides", "عمال خارقون" } },
    { "TIP_BUILD_SPEED_LOCKED", { "Build speed is locked because Instant Build is active", "已启用瞬间建造，建造速度已锁定", "즉시 건설이 활성화되어 건설 속도가 고정되었습니다", "Velocidad de construcción bloqueada por Construcción Instantánea", "Baugeschwindigkeit gesperrt, da Sofortbau aktiv ist", "Vitesse de construction verrouillée car la construction instantanée est active", "سرعة البناء مقفلة لأن البناء الفوري مفعل" } },
    { "LBL_BANK_COINS_FMT", { "%s: %d Coins", "%s: %d 金币", "%s: %d 코인", "%s: %d Monedas", "%s: %d Münzen", "%s : %d Pièces", "%s: %d عملة" } },
    { "LBL_TOP_BAR_KEY", { "Top Status Bar Hotkey", "顶部状态栏热键", "상단 상태 바 단축키", "Atajo de Barra Superior", "Statusleisten-Taste", "Raccourci Barre Supérieure", "مفتاح شريط الحالة العلوي" } },
    { "SLD_TOP_BAR_ALPHA", { "Top Bar Background Opacity", "顶部状态栏背景不透明度", "상단 상태 바 배경 불투명도", "Opacidad de Barra Superior", "Statusleisten-Deckkraft", "Opacité Barre Supérieure", "شفافية خلفية الشريط العلوي" } },
    { "SLD_HUD_CARD_ALPHA", { "Monitor Card Opacity", "监控卡片不透明度", "모니터 카드 불투명도", "Opacidad Tarjeta Monitor", "Monitor-Karten-Deckkraft", "Opacité Carte Moniteur", "شفافية بطاقة المراقبة" } },
    { "KEY_F4_SYNC", { "F4 (Pair with Monitor HUD)", "F4 (与监控HUD同步)", "F4 (모니터 HUD와 동기화)", "F4 (Vincular con Monitor)", "F4 (Mit Monitor koppeln)", "F4 (Lier au Moniteur)", "F4 (مزامنة مع لوحة الرصد)" } },
    { "KEY_NONE_OPT", { "Disabled", "禁用", "사용 안 함", "Desactivado", "Deaktiviert", "Désactivé", "معطل" } },
    { "STATE_ON", { "ENABLED", "已开启", "활성화", "ACTIVADO", "AKTIVIERT", "ACTIVÉ", "مفعل" } },
    { "STATE_OFF", { "DISABLED", "已关闭", "비활성화", "DESACTIVADO", "DEAKTIVIERT", "DÉSACTIVÉ", "معطل" } },
    { "TOAST_TOGGLE_FMT", { "%s: %s", "%s: %s", "%s: %s", "%s: %s", "%s: %s", "%s : %s", "%s: %s" } },
    { "TOAST_CONFIG_SAVED", { "Configuration saved to disk", "配置已保存到本地", "설정이 저장되었습니다", "Configuración guardada", "Konfiguration gespeichert", "Configuration enregistrée", "تم حفظ الإعدادات بنجاح" } },
    { "TOAST_CONFIG_LOADED", { "Configuration reloaded", "配置已重新加载", "설정을 다시 불러왔습니다", "Configuración recargada", "Konfiguration neu geladen", "Configuration rechargée", "تمت إعادة تحميل الإعدادات" } },
    { "TOAST_LANG_SET", { "Language: %s", "语言已切换: %s", "언어 변경: %s", "Idioma: %s", "Sprache: %s", "Langue : %s", "تم تغيير اللغة إلى: %s" } },
    { "TOAST_MOD_TAG", { "MOD", "模组", "모드", "MOD", "MOD", "MOD", "الإضافة" } },
    { "ALERT_WARNING_TAG", { "[ WARNING ] %s", "[ 警告 ] %s", "[ 경고 ] %s", "[ AVISO ] %s", "[ WARNUNG ] %s", "[ ALERTE ] %s", "[ تحذير ] %s" } },
    { "ALERT_NO_BUILDERS", { "No builders available! Kingdom repairs halted.", "缺少工匠！王国修复与建造工作已停滞。", "사용 가능한 일꾼이 없습니다! 왕국 수리가 중단되었습니다.", "¡No hay constructores disponibles! Reparaciones del reino detenidas.", "Keine Baumeister verfügbar! Reparaturen des Königreichs gestoppt.", "Aucun bâtisseur disponible ! Réparations du royaume suspendues.", "لا يوجد عمال بناء متاحون! توقفت أعمال إصلاح المملكة." } },
    { "CHK_PROTECT_CAMPS", { "Protect Vagrant Camps", "清理森林时保护游民营地", "숲 정리 시 난민 캠프 보호", "Proteger Campamentos de Vagabundos", "Vagabundenlager Schützen", "Protéger les Camps de Vagabonds", "حماية مخيمات المتشردين" } },
    { "CHK_PROTECT_MERCHANT", { "Protect Merchant Camp", "清理森林时保护商人营地", "숲 정리 시 상인 캠프 보호", "Proteger Campamento del Mercader", "Händlerlager Schützen", "Protéger le Camp du Marchand", "حماية مخيم التاجر" } },
    { "CHK_VERBOSE_LOGS", { "Detailed Runtime Logs (Menu Only)", "详细运行日志 (仅菜单显示/不弹窗)", "상세 런타임 로그 (메뉴 전용)", "Registros Detallados (Solo Menú)", "Detaillierte Protokolle (Nur Menü)", "Journaux Détaillés (Menu Seulement)", "سجلات تشغيل تفصيلية (للقائمة فقط)" } },
    { "LOG_FLT_ALL", { "All", "全部", "전체", "Todo", "Alle", "Tout", "الكل" } },
    { "LOG_FLT_ACTION", { "Action", "操作", "작업", "Acción", "Aktion", "Action", "إجراء" } },
    { "LOG_FLT_SUCCESS", { "Success", "成功", "성공", "Éxito", "Erfolg", "Succès", "نجاح" } },
    { "LOG_FLT_ERROR", { "Error", "失败", "오류", "Error", "Fehler", "Erreur", "خطأ" } },
    { "LOG_FLT_VERBOSE", { "Detail", "详情", "상세", "Detalle", "Detail", "Détail", "تفاصيل" } },
    { "LOG_COUNT_FMT", { "Showing %d / %d entries", "显示 %d / %d 条日志", "%d / %d개 로그 표시", "Mostrando %d / %d entradas", "%d / %d Einträge", "Affichage %d / %d entrées", "عرض %d / %d سجل" } },
    { "SEC_UPDATES", { "MOD UPDATES (GITHUB)", "模组更新 (GITHUB RELEASES)", "모드 업데이트 (GITHUB)", "ACTUALIZACIONES (GITHUB)", "MOD-UPDATES (GITHUB)", "MISES À JOUR (GITHUB)", "تحديثات الإضافة (GITHUB)" } },
    { "CHK_UPDATE_STARTUP", { "Check for Updates on Startup", "启动游戏时自动检查更新", "시작 시 업데이트 확인", "Buscar Actualizaciones al Iniciar", "Beim Start nach Updates suchen", "Vérifier les MàJ au Démarrage", "التحقق من التحديثات عند التشغيل" } },
    { "CHK_UPDATE_AUTO", { "Auto-Install Available Updates", "发现新版本时自动下载安装", "새 업데이트 자동 설치", "Auto-Instalar Actualizaciones", "Updates automatisch installieren", "Installer Auto les Mises à Jour", "تثبيت التحديثات المتاحة تلقائياً" } },
    { "BTN_CHECK_UPDATES", { "Check for Updates", "检查更新", "업데이트 확인", "Buscar Actualizaciones", "Nach Updates suchen", "Vérifier MàJ", "التحقق من التحديثات" } },
    { "BTN_INSTALL_UPDATE", { "Download & Install Update", "下载并安装更新", "업데이트 다운로드 및 설치", "Descargar e Instalar", "Herunterladen & Installieren", "Télécharger & Installer", "تنزيل وتثبيت التحديث" } },
    { "BTN_OPEN_RELEASES", { "Open GitHub Releases", "打开 GitHub 发布页 (手动)", "GitHub 릴리스 열기", "Abrir GitHub Releases", "GitHub-Releases öffnen", "Ouvrir GitHub Releases", "فتح صفحة الإصدارات (يدوي)" } },
    { "UPD_CURRENT_FMT", { "Current Version: %s", "当前版本: %s", "현재 버전: %s", "Versión Actual: %s", "Aktuelle Version: %s", "Version Actuelle : %s", "الإصدار الحالي: %s" } },
    { "UPD_STATUS_IDLE", { "Status: Not checked yet", "状态: 尚未检查", "상태: 아직 확인 안 함", "Estado: Sin comprobar", "Status: Noch nicht geprüft", "Statut : Non vérifié", "الحالة: لم يتم التحقق بعد" } },
    { "UPD_STATUS_CHECKING", { "Status: Checking GitHub Releases...", "状态: 正在连接 GitHub 检查更新...", "상태: GitHub 릴리스 확인 중...", "Estado: Comprobando GitHub...", "Status: Suche auf GitHub...", "Statut : Vérification GitHub...", "الحالة: جاري التحقق من GitHub..." } },
    { "UPD_STATUS_UPTODATE", { "Status: Up to date!", "状态: 已是最新版本！", "상태: 최신 버전입니다!", "Estado: ¡Actualizado!", "Status: Auf dem neuesten Stand!", "Statut : À jour !", "الحالة: الإضافة محدثة لآخر إصدار!" } },
    { "UPD_STATUS_AVAIL_FMT", { "Status: New update available -> %s", "状态: 发现新版本 -> %s", "상태: 새 업데이트 있음 -> %s", "Estado: Nueva versión disponible -> %s", "Status: Neues Update verfügbar -> %s", "Statut : Mise à jour dispo -> %s", "الحالة: يتوفر تحديث جديد -> %s" } },
    { "UPD_STATUS_DOWNLOADING_FMT", { "Status: Downloading update... %d%%", "状态: 正在下载更新... %d%%", "상태: 업데이트 다운로드 중... %d%%", "Estado: Descargando actualización... %d%%", "Status: Update wird geladen... %d%%", "Statut : Téléchargement... %d%%", "الحالة: جاري تنزيل التحديث... %d%%" } },
    { "UPD_STATUS_INSTALLING", { "Status: Installing updated version.dll...", "状态: 正在解压并替换 version.dll...", "상태: version.dll 설치 중...", "Estado: Instalando version.dll...", "Status: Installiere version.dll...", "Statut : Installation de version.dll...", "الحالة: جاري تثبيت version.dll..." } },
    { "UPD_STATUS_RESTART_FMT", { "Status: %s installed! Restart game to apply.", "状态: %s 已就绪！请重启游戏生效。", "상태: %s 설치 완료! 재시작 후 적용됩니다.", "Estado: ¡%s instalado! Reinicia el juego.", "Status: %s installiert! Spiel neu starten.", "Statut : %s installé ! Redémarrez le jeu.", "الحالة: تم تثبيت %s! أعد تشغيل اللعبة." } },
    { "UPD_STATUS_ERROR_FMT", { "Status: Error (%s)", "状态: 错误 (%s)", "상태: 오류 (%s)", "Estado: Error (%s)", "Status: Fehler (%s)", "Statut : Erreur (%s)", "الحالة: خطأ (%s)" } },
    { "BTN_HDR_UPDATE_FMT", { "UPDATE: %s", "新版本: %s", "업데이트: %s", "ACTUALIZAR: %s", "UPDATE: %s", "MÀJ: %s", "تحديث: %s" } },
    { "TOAST_UPDATER_TAG", { "Updater", "更新器", "업데이터", "Actualizador", "Updater", "Mise à jour", "التحديث" } },
    { "TOAST_UPDATE_AVAIL_FMT", { "New version %s available on GitHub! Check Settings.", "GitHub 发现新版本 %s！请在设置中更新。", "GitHub에 새 버전 %s 출시! 설정에서 확인하세요.", "¡Nueva versión %s en GitHub! Revisa Ajustes.", "Neue Version %s auf GitHub! Siehe Einstellungen.", "Nouvelle version %s sur GitHub ! Voir Paramètres.", "يتوفر إصدار جديد %s على GitHub! راجع الإعدادات." } },
    { "TOAST_UPDATE_INSTALLED_FMT", { "Update %s installed! Restart game to apply.", "更新 %s 安装完成！重启游戏后生效。", "업데이트 %s 설치 완료! 게임을 재시작하세요.", "¡Actualización %s instalada! Reinicia el juego.", "Update %s installiert! Spiel neu starten.", "Mise à jour %s installée ! Redémarrez le jeu.", "تم تثبيت التحديث %s! أعد تشغيل اللعبة." } },
    { "TOAST_UPDATE_UPTODATE", { "Kingdom Enhanced is already up to date.", "Kingdom Enhanced 已是最新版本。", "Kingdom Enhanced가 이미 최신 버전입니다.", "Kingdom Enhanced ya está actualizado.", "Kingdom Enhanced ist bereits aktuell.", "Kingdom Enhanced est déjà à jour.", "الإضافة محدّثة بالفعل إلى آخر إصدار." } },
    { "TAB_MUSIC", { "[ MUSIC ]", "[ 音乐电台 ]", "[ 음악 ]", "[ MÚSICA ]", "[ MUSIK ]", "[ MUSIQUE ]", "[ الموسيقى ]" } },
    { "HL_TAB_MUSIC", { "ROYAL JUKEBOX & SOUNDTRACK PLAYER", "皇家留声机与原声电台", "왕립 주크박스 & 사운드트랙", "ROCOLA REAL Y BANDA SONORA", "KÖNIGLICHE JUKEBOX & SOUNDTRACK", "JUKEBOX ROYAL & BANDE SONORE", "صندوق الموسيقى والموسيقى التصويرية" } },
    { "SUB_TAB_MUSIC", { "Browse every game soundtrack, control playback speed, repeat mode, favorites, and audio mix", "浏览游戏全部原声曲库，自由切换曲目、倍速、循环模式、收藏歌单与音效混音", "모든 게임 사운드트랙 탐색, 재생 속도, 반복 모드, 즐겨찾기 및 오디오 믹스 제어", "Explora todas las pistas del juego, controla velocidad, repetición, favoritos y mezcla", "Alle Spiel-Soundtracks durchsuchen, Tempo, Wiederholung, Favoriten & Mix steuern", "Parcourez les musiques du jeu, contrôlez vitesse, répétition, favoris et mixage", "استعرض جميع مقطوعات اللعبة وتحكم بالسرعة والتكرار والمفضلة ومستوى الصوت" } },
    { "SEC_MUSIC_NOW", { "NOW PLAYING", "正在播放", "현재 재생 중", "REPRODUCIENDO AHORA", "AKTUELLE WIEDERGABE", "EN COURS DE LECTURE", "قيد التشغيل الآن" } },
    { "SEC_MUSIC_CONTROLS", { "PLAYBACK & RADIO OPTIONS", "播放与电台控制", "재생 및 라디오 옵션", "OPCIONES DE REPRODUCCIÓN", "WIEDERGABE-OPTIONEN", "OPTIONS DE LECTURE", "خيارات التشغيل والراديو" } },
    { "SEC_MUSIC_MIXER", { "AUDIO MIXER", "混音器音量", "오디오 믹서", "MEZCLADOR DE AUDIO", "AUDIO-MIXER", "MIXEUR AUDIO", "مازج الصوت" } },
    { "SEC_MUSIC_LIBRARY", { "GAME SOUNDTRACK LIBRARY", "游戏原声曲库", "게임 사운드트랙 라이브러리", "BIBLIOTECA DE PISTAS", "SOUNDTRACK-BIBLIOTHEK", "BIBLIOTHÈQUE MUSICALE", "مكتبة موسيقى اللعبة" } },
    { "BTN_MUSIC_PLAY", { "Play", "播放", "재생", "Reproducir", "Abspielen", "Lire", "تشغيل" } },
    { "BTN_MUSIC_PAUSE", { "Pause", "暂停", "일시정지", "Pausar", "Pause", "Pause", "إيقاف مؤقت" } },
    { "BTN_MUSIC_STOP", { "Stop", "停止", "정지", "Detener", "Stopp", "Arrêter", "إيقاف" } },
    { "BTN_MUSIC_PREV", { "|< Prev", "|< 上一首", "|< 이전", "|< Anterior", "|< Zurück", "|< Préc.", "|< السابق" } },
    { "BTN_MUSIC_NEXT", { "Next >|", "下一首 >|", "다음 >|", "Siguiente >|", "Weiter >|", "Suiv. >|", "التالي >|" } },
    { "BTN_MUSIC_REFRESH", { "Refresh", "刷新曲库", "새로고침", "Actualizar", "Aktualisieren", "Actualiser", "تحديث القائمة" } },
    { "BTN_MUSIC_ALL", { "All Tracks", "全部曲目", "전체 곡", "Todas", "Alle Titel", "Toutes", "كل المقاطع" } },
    { "BTN_MUSIC_FAVS", { "Favorites", "我的收藏", "즐겨찾기", "Favoritas", "Favoriten", "Favoris", "المفضلة" } },
    { "LBL_MUSIC_IDLE", { "Idle (Waiting for game soundtrack)", "空闲 (等待游戏原声或手动选曲)", "대기 중 (사운드트랙 선택 가능)", "En espera (Elige una pista)", "Leerlauf (Warte auf Titel)", "En attente (Choisissez un titre)", "خامل (اختر مقطوعة للتشغيل)" } },
    { "LBL_MUSIC_PAUSED", { "PAUSED", "已暂停", "일시정지됨", "PAUSADO", "PAUSIERT", "EN PAUSE", "متوقف مؤقتاً" } },
    { "LBL_MUSIC_PLAYING", { "PLAYING", "播放中", "재생 중", "REPRODUCIENDO", "SPIELT", "LECTURE", "يتم التشغيل" } },
    { "LBL_MUSIC_SEARCH", { "Search tracks...", "搜索曲目名称...", "트랙 이름 검색...", "Buscar pistas...", "Titel suchen...", "Rechercher...", "ابحث عن مقطوعة..." } },
    { "LBL_MUSIC_COUNT_FMT", { "Showing %d / %d tracks", "显示 %d / %d 首曲目", "%d / %d곡 표시", "Mostrando %d / %d pistas", "Zeige %d / %d Titel", "%d / %d pistes affichées", "عرض %d / %d مقطوعة" } },
    { "LBL_MUSIC_REPEAT", { "Repeat & Radio Mode:", "循环与电台模式:", "반복 및 라디오 모드:", "Modo de Repetición:", "Wiederholungsmodus:", "Mode de Répétition :", "وضع التكرار والراديو:" } },
    { "OPT_REPEAT_OFF", { "Off (Game)", "默认 (游戏控制)", "끄기 (기본)", "Desactivado", "Aus (Spiel)", "Désactivé", "إيقاف (تلقائي)" } },
    { "OPT_REPEAT_ONE", { "Repeat One", "单曲循环", "한 곡 반복", "Repetir Una", "Titel wdh.", "Répéter Un", "تكرار واحدة" } },
    { "OPT_REPEAT_ALL", { "Repeat All (Radio)", "列表连续播放", "전체 반복 (연속)", "Repetir Todas", "Alle wdh.", "Répéter Tout", "تكرار الكل" } },
    { "OPT_REPEAT_SHUFFLE", { "Shuffle Radio", "随机电台播放", "셔플 라디오", "Aleatorio", "Zufallswiedergabe", "Aléatoire", "تشغيل عشوائي" } },
    { "SLD_MUSIC_SPEED", { "Playback Speed / Pitch", "播放速度 / 音调", "재생 속도 / 피치", "Velocidad / Tono", "Geschwindigkeit / Tonhöhe", "Vitesse / Hauteur", "سرعة التشغيل / النغمة" } },
    { "SLD_MUSIC_FADE", { "Crossfade / Fade-In", "切歌淡入时长", "페이드 전환 시간", "Fundido de Cambio", "Überblendzeit", "Fondu d'entrée", "مدة التدرج الصوتي" } },
    { "SLD_MUSIC_VOL", { "Music Volume", "音乐音量", "음악 볼륨", "Volumen de Música", "Musiklautstärke", "Volume Musique", "مستوى صوت الموسيقى" } },
    { "SLD_SFX_VOL", { "Game SFX Volume", "游戏音效音量", "효과음 볼륨", "Volumen de Efectos", "Effektlautstärke", "Volume Effets", "مستوى صوت المؤثرات" } },
    { "CHK_MUSIC_LOCK", { "Lock Music (Block Game Override)", "锁定曲目 (防止被昼夜切换打断)", "트랙 잠금 (게임 자동 변경 차단)", "Bloquear Pista (Sin Interrupción)", "Musik sperren (Kein Wechsel)", "Verrouiller Piste (Bloquer Jeu)", "قفل الموسيقى (منع مقاطعة اللعبة)" } },
    { "CHK_MUSIC_ONLY", { "Music-Only Focus (Mute Game SFX)", "纯音乐模式 (静音游戏音效)", "음악 집중 모드 (효과음 끄기)", "Solo Música (Silenciar SFX)", "Nur Musik (SFX stummschalten)", "Musique Seule (Couper SFX)", "وضع الموسيقى فقط (كتم المؤثرات)" } },
    { "CHK_MUSIC_FAV_ONLY", { "Play Favorites Only", "仅播放收藏曲目", "즐겨찾기만 재생", "Solo Favoritas", "Nur Favoriten abspielen", "Favoris Uniquement", "تشغيل المفضلة فقط" } },
    { "CHK_MUSIC_TOASTS", { "Now-Playing Toast Alerts", "切歌桌面提示弹窗", "곡 변경 알림 표시", "Notificaciones al Cambiar Pista", "Titelwechsel-Benachrichtigung", "Alertes Changement de Piste", "إشعارات تغيير المقطوعة" } },
    { "LBL_MUSIC_PLAY_KEY", { "Music Play/Pause Key", "音乐 播放/暂停 热键", "음악 재생/일시정지 키", "Tecla Reproducir/Pausar", "Musik Start/Pause Taste", "Touche Lecture/Pause", "زر تشغيل/إيقاف الموسيقى" } },
    { "LBL_MUSIC_NEXT_KEY", { "Music Next Track Key", "音乐 下一首 热键", "음악 다음 곡 키", "Tecla Siguiente Pista", "Nächster Titel Taste", "Touche Piste Suivante", "زر المقطوعة التالية" } },
    { "TOAST_MUSIC_TAG", { "Music", "音乐", "음악", "Música", "Musik", "Musique", "موسيقى" } },
    { "TOAST_MUSIC_PLAYING_FMT", { "Now Playing: %s", "正在播放: %s", "현재 재생: %s", "Reproduciendo: %s", "Spielt: %s", "Lecture : %s", "قيد التشغيل: %s" } },
};

void SetLanguage(Lang lang) {
    g_currentLang = lang;
}

Lang GetLanguage() {
    return g_currentLang;
}

bool IsRTL() {
    return g_currentLang == Lang::Arabic;
}

const char* TR_RAW(const char* key) {
    if (!key) return "";
    auto it = kDict.find(key);
    if (it == kDict.end()) return key;

    const char* str = nullptr;
    switch (g_currentLang) {
        case Lang::Chinese: str = it->second.zh; break;
        case Lang::Korean:  str = it->second.ko; break;
        case Lang::Spanish: str = it->second.es; break;
        case Lang::German:  str = it->second.de; break;
        case Lang::French:  str = it->second.fr; break;
        case Lang::Arabic:  str = it->second.ar; break;
        case Lang::English:
        default:            str = it->second.en; break;
    }
    return str ? str : it->second.en;
}

const char* TR(const char* key) {
    const char* str = TR_RAW(key);
    if (g_currentLang == Lang::Arabic && str && HasArabic(str)) {
        static std::unordered_map<std::string, std::string> s_arabicShapedCache;
        if (s_arabicShapedCache.size() > 1024) s_arabicShapedCache.clear();
        auto cached = s_arabicShapedCache.find(str);
        if (cached != s_arabicShapedCache.end()) {
            return cached->second.c_str();
        }
        std::string shaped = ShapeArabic(str);
        s_arabicShapedCache[str] = shaped;
        return s_arabicShapedCache[str].c_str();
    }
    return str;
}

std::string TR_FMT(const char* key, ...) {
    const char* fmt = TR_RAW(key);
    if (!fmt) return "";
    char buf[1024];
    va_list args;
    va_start(args, key);
    vsnprintf(buf, sizeof(buf), fmt, args);
    va_end(args);
    buf[sizeof(buf) - 1] = '\0';
    if (g_currentLang == Lang::Arabic) {
        return ShapeDynamic(buf);
    }
    return std::string(buf);
}

const char* GetLanguageName(Lang lang) {
    switch (lang) {
        case Lang::Chinese: return "Simplified Chinese";
        case Lang::Korean:  return "Korean";
        case Lang::Spanish: return "Español";
        case Lang::German:  return "Deutsch";
        case Lang::French:  return "Français";
        case Lang::Arabic:  return "العربية (Arabic)";
        case Lang::English:
        default:            return "English";
    }
}

const std::string& GetAllChineseGlyphText() {
    static std::string s_allZh;
    if (s_allZh.empty()) {
        s_allZh.reserve(16384);
        // Extra catalog / DLC / map terms not necessarily in kDict
        s_allZh += "忒弩炮投石车神像隐士小屋游民营地贪婪瞬砍伐弓箭骑矛盾镰镖萨狮鹫蜥蜴蝎圣甲虫法老冥杖锤笛桶壕堡码船"
                   "骆驼鳄鱼黑猫战车骷髅马熊鹿独角兽狮鹫战马蜥蜴狼野猪火马死灵马斯莱普尼尔驯鹿猫战车独眼巨人"
                   "波塞冬赫耳墨斯阿耳忒弥斯赫菲斯托斯阿努比斯孔苏拉神权杖亡灵之书连枷雷神之锤海姆达尔号角赫尔镰刀"
                   "春季夏季秋季冬季白天黄昏夜晚血月晴朗雨雾雷暴沙尘暴";
        for (const auto& kv : kDict) {
            if (kv.second.zh && kv.second.zh[0]) {
                s_allZh += kv.second.zh;
            }
        }
    }
    return s_allZh;
}
