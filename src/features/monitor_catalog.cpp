#include "monitor_catalog.h"
#include <algorithm>
#include <mutex>
#include <unordered_map>

static std::vector<CatalogEntry> s_entries;
static std::unordered_map<std::string, size_t> s_keyIndex;
static std::once_flag s_catalogInitFlag;

struct RawCatalogItem {
    const char* key;
    const char* name;
    const char* nameZh;
    const char* description;
    const char* descriptionZh;
    const char* advice;
    const char* adviceZh;
    const char* category;
    const char* categoryZh;
};

static const RawCatalogItem kRawItems[] = {

        // --- Hermits & Conversions ---
        { "hermitfire", "Fire Hermit", "火焰隐士",
          "Converts an eligible archer tower into a fire tower.", "将满足条件的弓箭塔改造成火焰塔。",
          "The converted tower requires builders.", "改造后需要操作工匠。", "Special", "特殊" },

        { "hermitknight", "Warrior Hermit", "军队招募隐士",
          "Converts an eligible archer tower into an extra squad recruitment tower.", "将满足条件的弓箭塔改造成额外军队招募塔。",
          "Adds a recruitment point, not population or automatic promotions.", "增加招募入口，不会直接增加人口或自动晋升。", "Special", "特殊" },

        { "hermitbaker", "Bakery Hermit", "面包／酿造隐士",
          "Converts an eligible archer tower into a bakery or brewery to attract vagrants.", "将满足条件的弓箭塔改造成吸引游民的面包或酿造设施。",
          "Buy treats; recruit arrivals with coins before they eat to save food.", "制作食物吸引游民；游民吃下后成为平民，也可提前金币招募以节省食物。", "Special", "特殊" },

        { "hermitballista", "Ballista Hermit", "弩炮隐士",
          "Converts an eligible archer tower into a ballista tower.", "将满足条件的弓箭塔改造成弩炮塔。",
          "Builders operate the converted tower instead of ordinary tower archers.", "改造后由工匠操作，不再是普通弓手驻塔。", "Special", "特殊" },

        { "hermithorn", "Horn Hermit", "号角隐士",
          "Converts an eligible wall into a war horn rally wall.", "将满足条件的城墙改造成号角城墙，用于召集军队。",
          "Rallying concentrates troops to this side; watch the opposite defense.", "召集会集中兵力到这一侧，注意另一侧防线。", "Special", "特殊" },

        { "hermitstable", "Stable Hermit", "马厩隐士",
          "Converts an eligible farmhouse into a stable for mount management.", "将满足条件的农舍改造成马厩，用于管理坐骑。",
          "Conversion replaces farming; consider crop income loss.", "改造会替换农田用途，先考虑粮食收入。", "Special", "特殊" },

        // --- Defensive Structures ---
        { "wall", "Wall", "城墙",
          "Blocks ground enemies, protecting subjects inside; flying enemies can bypass.", "阻挡地面敌人，保护城内人员；飞行敌人可越过城墙。",
          "Upgrades require builders; night construction weakens defense.", "升级需要工匠施工，夜间施工会削弱防守。", "Defense", "防御" },

        { "hornwall", "War Horn Wall", "号角城墙",
          "The horn rallies forces to this side for concentrated defense.", "吹响号角召集军队到这一侧，集中防御。",
          "Watch the opposite defense; rallying does not increase soldier count.", "注意另一侧防线，召集不会增加士兵数量。", "Defense", "防御" },

        { "tower", "Archer Tower", "弓箭塔",
          "Gives archers an elevated vantage point to shoot enemies with shelter.", "供弓箭手驻守射击；容量、遮蔽和特殊改造随等级变化。",
          "Stationed archers leave ground squads and hunting duty.", "驻塔弓手会离开地面狩猎与部队岗位，建设前考虑位置。", "Defense", "防御" },

        { "firetower", "Fire Tower", "火焰塔",
          "Operated by a builder, hurls fire projectiles to incinerate waves.", "由工匠操作，发射火焰投射物支援防线。",
          "Requires the fire hermit and builders; not an archer tower.", "需要火焰隐士和操作工匠；不是弓手驻塔。", "Defense", "防御" },

        { "ballista", "Ballista Tower", "弩炮塔",
          "Heavy siege weapon operated by a builder that pierces enemy lines.", "由工匠操作的大型弩炮，用巨型弩箭支援防线。",
          "Requires the ballista hermit; devastates large enemy groups.", "需要弩炮隐士完成改造；对大群敌军极具杀伤力。", "Defense", "防御" },

        { "catapult", "Catapult", "投石车",
          "Operated by builders, flings stone boulders to crush enemy swarms.", "由工匠操作，向敌群抛射石弹支援防线。",
          "Protect the operator position; flame barrels can be purchased for fire damage.", "守住操作位置；火焰桶是另行购买的强化弹药。", "Defense", "防御" },

        { "barrel", "Flame Barrel", "火焰桶",
          "Ammunition for catapults that ignites groups of Greed on impact.", "供投石车使用的火焰弹药，用于点燃敌群。",
          "Requires catapult and builders; barrels deplete per shot.", "需要投石车及操作工匠；桶是消耗性弹药。", "Defense", "防御" },

        // --- Kingdom Construction & Expansion ---
        { "castle", "Town Center / Castle", "城堡／营地中心",
          "Advances the kingdom tier, unlocking new tools, squads, and defenses.", "提升王国建设阶段，开放对应的工具、军队与设施。",
          "Unlock stone/iron tech first, then pay upgrades for builder construction.", "先解锁建设科技，再支付升级；升级仍需要工匠施工。", "Construction", "建设" },

        { "campfire", "Campfire", "营地中心",
          "The heart of the kingdom and the foundation of early development.", "王国的中心，也是早期建设入口。",
          "Secure recruits, tools, and defenses on both sides before expanding outward.", "先稳定招募、工具和两侧防线，再向外扩张。", "Construction", "建设" },

        { "border", "Kingdom Border", "王国边界",
          "Marks the current outer frontier of the kingdom territory.", "标记王国建设区域与防线边界。",
          "Expansion depends on clearing trees and securing safe perimeter.", "能否建设由实际区域决定；边界标记并不是城墙。", "Construction", "建设" },

        // --- Population & Recruitment ---
        { "beggarcamp", "Vagrant Camp", "游民营地",
          "Camps in the wilderness where vagrants spawn, waiting for monarch coins.", "招募新成员的来源，游民在此刷新等待君主赏赐。",
          "Do not cut down the trees immediately bordering the camp or it disappears.", "砍伐紧邻营地的树木会导致营地永久消失。", "Population", "人口" },

        { "beggar", "Vagrant", "游民",
          "Takes a coin to become an unemployed peasant, ready to pick up a tool.", "获得招募金币后成为待业平民，再领取工具进入对应职业。",
          "Recruitment does not assign a job; they require bows, hammers, or scythes.", "仅招募不会自动成为工匠或弓手，需要有可用工具。", "Population", "人口" },

        { "citizenhouse", "Citizen House", "市民之家",
          "Built on former vagrant camps, allowing paid recruitment directly at walls.", "在原游民营地遗址建造，提供付费招募待业平民的入口。",
          "Residents require house payments; they do not pick up dropped coins.", "这里的居民需向房屋支付费用招募，不会捡地上的招募金币。", "Population", "人口" },

        // --- Economy & Tools ---
        { "bow", "Bow Tool", "弓箭工具",
          "Pick up by citizens to become archers for hunting and defense.", "供待业平民领取并成为弓箭手，参与狩猎、守城或部队。",
          "Stock is separate from equipped archers; surplus tools wait on racks.", "工具库存与已装备人员分别统计，储备工具留在架上。", "Tools", "工具" },

        { "hammer", "Hammer Tool", "工匠工具",
          "Pick up by citizens to become builders for constructing, repairing, and siege engines.", "供待业平民领取并成为工匠，负责建造、维修和操作工程设施。",
          "Keep ample builders to repair walls quickly during blood moon assaults.", "保持充沛的工匠数量以便在血月攻城时迅速抢修城墙。", "Tools", "工具" },

        { "scythe", "Farmer Scythe", "农民工具",
          "Pick up by citizens to become farmers, cultivating crop fields for high coin yield.", "供待业平民领取并成为农民，耕种可用农田产生丰厚金币。",
          "Requires farms with available water plots; buying scythes alone gives no coins.", "需要农舍与可用水田；仅购买镰刀不会产生收入。", "Tools", "工具" },

        { "pike", "Pike Tool", "长枪工具",
          "Pick up by citizens to become pikemen, defending walls and fishing for coins by day.", "供待业平民领取并成为长枪兵，参与守城并在白天捕鱼产币。",
          "Pikes break during heavy combat; replenish racks regularly.", "长枪会在激烈战斗中损耗，需定期补充工具架。", "Tools", "工具" },

        { "shield", "Squire Shield", "军队招募旗",
          "Purchased to recruit a squire who leads an offensive escort squad.", "购买盾牌供待业平民领取，成为带领弓箭手卫队的基础队长。",
          "Captains rally up to 4 archers into an attack squad.", "队长会组织最多4名弓手组编成护送攻击部队。", "Military", "军队" },

        { "sword", "Knight Upgrade", "骑士升级装备",
          "Upgrades an existing squire into a heavily armored Knight.", "购买装备供已有侍从领取，晋升为全副武装的高阶骑士。",
          "Requires existing squires; increases shield hit durability significantly.", "需要已有基础侍从；大幅提升防卫与抗伤能力。", "Military", "军队" },

        { "farmhouse", "Farmhouse", "农舍",
          "Base station for farmers to cultivate nearby soil plots for coin generation.", "支持周边农田；升级为水车农舍后，农民可在附近留宿。",
          "Level 2 watermill allows farmers to stay overnight rather than walking back to town.", "升级水车后农民可在野外就地过夜，大幅提升白天产币效率。", "Economy", "经济" },

        { "bank", "Banker", "银行／银行家",
          "Stores surplus coins safely in the castle treasury, generating daily interest.", "接收金币存入国库并产生利息，在君主需要时返还存款。",
          "Deposit during peaceful days so you have a reservoir for blood moons and winter.", "平时多存入多余金币，以便在血月与严冬时提取周转。", "Economy", "经济" },

        { "chest", "Treasure Chest", "宝箱",
          "Wilderness chest offering bonus coins or gems when opened by the monarch.", "荒野宝箱，由君主打开后获得大量金币或珍贵宝石。",
          "One-time collectable; open early to accelerate your economy.", "一次性资源；及早开启以加速初期开荒扩张。", "Exploration", "探索" },

        // --- Technology & Landmarks ---
        { "quarry", "Stone Shrine (Quarry)", "中阶建设科技设施",
          "Unlocks stone construction tier for walls, towers, and castle fortifications.", "石矿设施，用于解锁中阶石制建筑科技。",
          "Enables tier 3 and 4 stone walls that survive standard greed waves easily.", "解锁3级与4级石墙，足以抵御普通敌袭波次。", "Tech", "科技" },

        { "mine", "Iron Shrine (Mine)", "高阶建设科技设施",
          "Unlocks iron construction tier for indestructible defensive walls and high towers.", "铁矿设施，用于解锁高阶铁制防御建筑科技。",
          "Required for top-tier kingdom upgrades, forge equipment, and castle keeps.", "顶级防线、铁城墙与锻造设施的必备前置条件。", "Tech", "科技" },

        { "statuearcher", "Archer Statue", "弓箭手雕像",
          "Imbues all kingdom archers with pinpoint accuracy, doubling hunting and combat DPS.", "提高所有弓箭手的射击精准度，使狩猎与防守效率倍增。",
          "Keep activated before blood moons to wipe out oncoming runners.", "在血月前保持激活，让弓箭雨精准消灭高速冲锋的贪婪怪。", "Statue", "雕像" },

        { "statueworker", "Builder Statue", "工匠雕像",
          "Fortifies wall durability, allowing fortifications to endure sustained battering.", "强化城墙的耐久上限，提升防线承受强力撞击的能力。",
          "Essential in late campaign islands with breeders and crown stealers.", "在后期岛屿面对巨怪狂砸时至关重要的防御增益。", "Statue", "雕像" },

        { "statuefarmer", "Farmer Statue", "农民雕像",
          "Expands the crop yield and plot support capacity of all active farms.", "增加农场可支持的农田地块，提高粮食产金速率。",
          "Boosts kingdom treasury rapidly during spring and summer seasons.", "在春季与夏季能极大加速国库金币积累。", "Statue", "雕像" },

        { "statueknight", "Knight Statue", "骑士雕像",
          "Grants knights a devastating charging thrust attack that pierces greed ranks.", "赋予骑士强力的突进冲锋攻击能力，直接穿透击退敌群。",
          "Transforms squads from purely defensive walls into lethal strike forces.", "让防卫部队具备主动击破强力敌怪的突围能力。", "Statue", "雕像" },

        // --- Mounts ---
        { "horse", "Default Horse", "起始马",
          "Balanced mount with moderate speed and stamina, grazing on grass to recover.", "基础马匹，速度与耐力均衡，通过在草地进食恢复体力。",
          "Sprint only when necessary; maintain stamina buffer against unexpected greed.", "尽量保留体力缓冲以防突发敌袭。", "Mount", "坐骑" },

        { "griffin", "Griffin", "狮鹫",
          "Can eat anywhere to recover stamina. Wings blow powerful gust to knock back greed.", "可在任意地形进食恢复耐力；扇动巨翼可击退并缓速敌群。",
          "One of the strongest all-around mounts in the game; flap wings at walls to protect troops.", "全能顶级坐骑，在城墙前扇翅可大幅缓解防守压力。", "Mount", "坐骑" },

        { "stag", "Great Stag", "雄鹿",
          "Fast sprinter in dense forests. Seduces wild deer to follow you straight to archers.", "森林中奔跑极快；能吸引野鹿跟随，轻松引诱猎物给弓箭手射杀。",
          "Exceptional for early game cash farming by herding wild deer herds into town.", "前期通过赶鹿进城狩猎可迅速赚取海量第一桶金。", "Mount", "坐骑" },

        { "bear", "Great Bear", "巨熊",
          "Charges while sprinting, dealing continuous attack damage to animals and greed.", "奔跑时向前扑击，能直接扑杀沿途的小怪与野生猎物。",
          "High offensive power; keep an eye on fatigue to avoid stopping in front of greed.", "进攻性极强，注意耐力消耗以防在怪物面前力竭停步。", "Mount", "坐骑" },

        { "lizard", "Lizard", "烈火蜥蜴",
          "Breathes bursts of lingering flame that burn ground enemies to ashes.", "向前喷出炽热烈焰，在地面留下持续灼烧伤害的火墙。",
          "Recovers by sunbathing in daylight; plans runs carefully during nights and winter.", "白天晒太阳恢复体力；夜间和冬季需谨慎规划耐力。", "Mount", "坐骑" },

        { "unicorn", "Unicorn", "独角兽",
          "Spits out 3 coins each time it grazes on grass; outstanding economic engine.", "每次在草地进食后都会产出3枚金币，是强劲的经济型坐骑。",
          "Coin production has a cooldown; winter removes grass so coins stop.", "产币有内置冷却；冬季缺少青草将无法产币。", "Mount", "坐骑" },

        { "warhorse", "Warhorse", "重装战马",
          "Triggers a protective battle aura shielding nearby subjects from all damage.", "发动能力可为附近臣民提供抵御伤害的战甲光环。",
          "Buffs squires and archers during wall breaches to prevent crown loss.", "在城墙吃紧时开启光环，有效保护防守部队免受重创。", "Mount", "坐骑" },

        { "undeadhorse", "Undead Steed", "亡灵马",
          "Dead Lands mount with eerie speed and high endurance across desolate soil.", "死寂之地专属坐骑，在荒芜土地上拥有极佳的奔跑耐力。",
          "Still requires grazing to restore vigor; stamina drain is low.", "耐力消耗极慢，适合大跨度巡视防线。", "Mount", "坐骑" },

        { "wolf", "Dire Wolf", "巨狼",
          "Norse Lands predator with fierce multi-strike pounce attacks on ground enemies.", "北欧主题猛兽，能发动凶猛的连续扑击重创小型敌怪。",
          "Howls under moonlight outside forests to replenish its hunger.", "在森林外的月光下长嗥即可恢复体力。", "Mount", "坐骑" },

        { "sleipnir", "Sleipnir", "八足神马",
          "Norse mythological mount that dashes forward, leaving a scorching trail of fire.", "北欧神话八足马，可高速向前冲锋并在身后留下一道火径。",
          "Excellent for charging past enemy siege lines while burning runners.", "适合冲破敌阵并在撤退路线上阻击追兵。", "Mount", "坐骑" },

        { "kelpie", "Kelpie", "水马",
          "Summons tidal water waves to push enemies back in warm seasons, and ice walls in winter.", "暖季释放水浪冲退敌军，冬季则召唤冰墙阻挡怪物。",
          "Drinks from any water pool or riverbank to recover stamina instantly.", "可在任意水塘或河畔吸水快速恢复耐力。", "Mount", "坐骑" },

        { "goldenboar", "Golden Boar", "黄金野猪",
          "Roots into the ground to recover stamina, unearthing coins and fertilizing farms.", "主动拱地即可恢复耐力，有几率挖出金币并大幅强化周边农田。",
          "Independent of grass; great for recovering in desolate winter landscapes.", "不依赖青草恢复体力，在荒凉的冬季依然能稳健跑图。", "Mount", "坐骑" },

        // --- Threats & Enemies ---
        { "portal", "Greed Portal", "敌方传送门",
          "Nether portal that spawns nighttime greed waves. Attacking it triggers retaliation.", "夜间刷怪传送门；派出部队摧毁后会触发狂暴反扑血月。",
          "Gather high-tier squads and plenty of archers before launching an assault.", "出征前务必集结满编高级骑士卫队与充足兵力。", "Threat", "威胁" },

        { "cave", "Cliff Portal (Cave)", "悬崖洞穴",
          "The heart of the Greed hive on the island. Destroying it with a bomb secures the island.", "贪婪怪的悬崖主巢；护送炸弹队进入洞穴并成功引爆即可彻底净化本岛。",
          "Requires castle bomb forge, builders, escort knights, and a defensive exit run.", "需要炸弹工坊、工匠、护卫骑士，引爆后需迅速骑马逃出生天。", "Threat", "威胁" },

        { "greed", "Greedling", "贪婪怪",
          "Basic infantry of the Greed army that steals loose coins and civilian tools.", "基础贪婪小怪，会捡走地面的金币并敲落臣民的工具武器。",
          "Easy prey for archer volleys; lethal when arriving in massive swarms.", "在箭雨下极其脆弱，但成群结队蜂拥而至时仍具威胁。", "Threat", "威胁" },

        { "maskedgreed", "Masked Greed", "戴面具贪婪怪",
          "Heavily armored variant wearing wooden or stone masks that deflect early arrows.", "佩戴面具的重装变体，能弹开前几发迎面射来的弓箭。",
          "Takes multiple hits or catapult stones to break their armor.", "需要多重箭矢或投石车重砸才能破除面具防御。", "Threat", "威胁" },

        { "floater", "Floater", "飞行贪婪怪",
          "Winged flying abomination that glides over walls to abduct stationed citizens.", "长有蝠翼的飞天怪，能直接越过城墙抓走驻守的臣民。",
          "Requires roofed towers or ballistas to bring down before they reach inner town.", "需要带顶棚的瞭望塔或弩炮在其掠走人员前予以击落。", "Threat", "威胁" },

        { "breeder", "Breeder", "巨型孕育怪",
          "Colossal brute that slams walls with crushing force and vomits new greedlings.", "体型庞大的巨型贪婪怪，撞击城墙破坏力极大，并会吐出新的小怪。",
          "Can pick up catapult stones and throw them back; prioritize with fire and catapults.", "甚至能拾起石弹反掷；需集中弩炮、烈火与密集箭雨全力击杀。", "Threat", "威胁" },

        { "crownstealer", "Crown Stealer", "偷冠怪",
          "Hyper-agile assassin that leaps over walls directly aiming to snatch monarch's crown.", "身手极度敏捷的刺客怪物，能飞檐走壁直扑君主头顶盗取王冠。",
          "Stay behind dense archer lines; never approach walls alone when stealers arrive.", "当偷冠怪出现时，切勿单骑靠近前线，应退入密集箭阵中规避。", "Threat", "威胁" },

        // --- Pharaoh Lands DLC ---
        { "hermitdemolisher", "Demolisher Hermit", "爆破隐士",
          "Upgrades a tower into a siege demolisher structure that blasts boulders at advancing waves.", "可将满级塔楼改造为专精拆毁与范围打击的爆破塔防工事。",
          "Useful against dense waves and late-game siege assaults in Pharaoh Lands.", "适合在法老之地应对密集敌群与强力攻城波次。", "Special", "特殊" },

        { "statuejavelin", "Javelin Statue", "标枪兵神像",
          "Blesses Javelin Throwers with enhanced range and piercing thrown firepower.", "为标枪手提供神像祝福，显著增强投掷射程与穿透杀伤力。",
          "Activate before heavy desert nights to strengthen frontline defense.", "在沙漠夜袭来临前激活，可大幅稳固前线投矛火力。", "Statue", "神像" },

        { "javelin", "Javelin", "标枪",
          "Recruits a peasant into a Javelin Thrower capable of ranged piercing throws.", "游民拾取后转职为标枪手，能投掷穿透性标枪攻击敌人。",
          "Great frontline hybrid alongside archers in Pharaoh Lands.", "在法老之地与弓箭手搭配能形成极佳的中近程火力网。", "Tool", "工具" },

        { "papyrus", "Papyrus Scroll", "莎草纸卷轴",
          "Equips builders and farmers with sacred scrolls to boost kingdom crafts.", "工匠或农夫拾取莎草纸卷轴后获得法老之地特殊技艺加成。",
          "Upgrade active workers and farmers for stronger desert economy.", "为工匠与农夫配发卷轴以全面提升法老之地生产力。", "Tool", "工具" },

        { "camel", "Camel", "骆驼",
          "Desert mount adapted to arid sands with steady stamina and resilience.", "适应沙漠环境的骆驼坐骑，耐力持久且擅长长途跋涉。",
          "Reliable early Pharaoh Lands mount for crossing wide desert islands.", "法老之地前期非常稳健的沙漠长途坐骑。", "Mount", "坐骑" },

        { "crocodile", "Crocodile", "尼罗鳄",
          "Fierce Nile predator mount capable of devastating close-range ambush lunges.", "凶猛的尼罗河鳄鱼坐骑，擅长近距离强力撕咬与突袭。",
          "Activate its bite ability near enemy clusters outside outer walls.", "在墙外接近敌群时触发技能可迅速清理先锋怪物。", "Mount", "坐骑" },

        { "blackcat", "Black Cat", "神殿黑猫",
          "Agile sacred feline mount that dashes swiftly and leaps through danger.", "敏捷优雅的神殿黑猫坐骑，速度极快并能灵巧突围。",
          "Ideal for rapid reconnaissance across sprawling Pharaoh Lands maps.", "极佳的侦察坐骑，适合在辽阔沙漠地图高速巡逻。", "Mount", "坐骑" },

        { "scarab", "Scarab", "圣甲虫",
          "Armored solar beetle mount that channels sun-forged power against the Greed.", "身披甲壳的圣甲虫坐骑，能释放太阳神圣之力击退贪婪怪。",
          "Time its ability when enemies stack against your desert fortifications.", "在敌军聚集攻墙时释放圣甲虫能力效果极佳。", "Mount", "坐骑" },

        { "scorpion", "Scorpion", "巨蝎",
          "Venomous desert arachnid mount that strikes enemies with its armored tail.", "剧毒沙漠巨蝎坐骑，挥舞尾刺重创并震慑来犯的贪婪怪。",
          "Effective defensive mount around frontier walls during dusk raids.", "黄昏来袭时驻守前线墙外反制敌军非常有效。", "Mount", "坐骑" },

        { "egyptchariot", "Egypt Chariot", "埃及战车",
          "Royal desert war chariot built for high-speed charges across sand dunes.", "皇家埃及战车，兼具霸气外观与沙丘高速突击性能。",
          "Best used on open flat terrain for rapid reinforcement between walls.", "在平坦沙地疾驰支援东西两翼防线极为高效。", "Mount", "坐骑" },

        { "skeletonhorse", "Skeleton Horse", "骷髅战马",
          "Undead skeletal steed of Pharaoh Lands with tireless spectral endurance.", "法老之地的亡灵骷髅战马，拥有充沛耐力与诡谲威压。",
          "Consistent endurance mount that ignores harsh desert fatigue.", "耐力极其持久，无需担心在荒漠中频繁力竭。", "Mount", "坐骑" },

        { "lurker", "Lurker", "潜伏怪",
          "Camouflaged Greed ambusher in Pharaoh Lands that hides in trees and strikes.", "潜伏于树丛或阴影中的法老之地新型贪婪怪，擅长发动突袭。",
          "Clear nearby desert foliage near outer walls so Lurkers have no ambush cover.", "清理城墙附近危险树林，消除潜伏怪的伏击掩体。", "Threat", "威胁" }
};

struct KoCatalogInfo {
    const char* name;
    const char* desc;
    const char* advice;
    const char* category;
};

struct ArCatalogInfo {
    const char* name;
    const char* desc;
    const char* advice;
    const char* category;
};

static const std::unordered_map<std::string, ArCatalogInfo> kArCatalog = {
    { "hermitfire",     { "ناسك النار", "يحول برج الرماة المؤهل إلى برج ناري يقذف كرات اللهب.", "يتطلب البرج المحول عمال بناء لتشغيله بدلاً من الرماة العاديين.", "مميز" } },
    { "hermitknight",   { "ناسك الفرسان", "يحول برج الرماة المؤهل إلى برج تجنيد يضيف كتيبة فرسان إضافية.", "يمنحك نقطة تجنيد لفرسان إضافيين دون زيادة السكان تلقائياً.", "مميز" } },
    { "hermitbaker",    { "ناسك المخبز", "يحول برج الرماة المؤهل إلى مخبز يصنع الخبز لجذب المشردين.", "اشترِ الخبز لجذب المشردين تلقائياً؛ جندهم بالذهب قبل الأكل لتوفير الطعام.", "مميز" } },
    { "hermitballista", { "ناسك الباليستا", "يحول برج الرماة المؤهل إلى منصة باليستا عملاقة تخترق الأعداء.", "يقوم عمال البناء بتشغيل البرج المحول؛ فتاك جداً ضد الحشود الكبيرة.", "مميز" } },
    { "hermithorn",     { "ناسك بوق الحرب", "يحول الجدار الدفاعي المؤهل إلى جدار بوق حربي لحشد القوات.", "نفخ البوق يجمع المقاتلين في هذا الجانب؛ راقب دفاعات الجانب الآخر.", "مميز" } },
    { "hermitstable",   { "ناسك الإسطبل", "يحول المزرعة المؤهلة إلى إسطبل لحفظ وامتطاء الممتطيات المكتشفة.", "يحول المزرعة بالكامل؛ احسب حساب نقص عائدات المحاصيل الزراعية.", "مميز" } },
    { "wall",           { "الجدار الدفاعي", "يصد الأعداء الأرضيين ويحمي الرعايا؛ الأعداء الطائرون يتجاوزونه.", "تطوير الجدران يتطلب عمالاً؛ البناء أثناء الليل يضعف خطوط الدفاع.", "دفاع" } },
    { "hornwall",       { "جدار بوق الحرب", "ينفخ البوق لحشد القوات إلى هذا الجانب لتركيز الدفاع والصمود.", "انتبه للجانب المقابل؛ نفخ البوق يجمع الجنود ولا يزيد عددهم الإجمالي.", "دفاع" } },
    { "tower",          { "برج الرماة", "يوفر للرماة موقعاً مرتفعاً ومحمياً لإطلاق السهام بدقة متناهية.", "الرماة المتمركزون في الأبراج ينقطعون عن الصيد ومهام الأرض.", "دفاع" } },
    { "firetower",      { "برج النار", "يشغله عامل بناء لإطلاق قذائف نارية تحرق موجات الوحوش المتقدمة.", "يتطلب ناسك النار وعمال بناء لتشغيله؛ ليس برج رماة عادي.", "دفاع" } },
    { "ballista",       { "برج الباليستا", "سلاح حصار ثقيل يشغله عامل بناء يطلق سهاماً ضخمة تخترق خطوط العدو.", "يتطلب ناسك الباليستا؛ فعال للغاية ضد المجموعات الضخمة من الوحوش.", "دفاع" } },
    { "catapult",       { "المنجنيق", "يشغله عمال البناء لقذف صخور ضخمة تسحق أسراب الوحوش المهاجمة.", "احمِ موقع المشغلين؛ يمكن شراء براميل الزيت لتسديد ضربات نارية حارقة.", "دفاع" } },
    { "barrel",         { "برميل النار", "ذخيرة حارقة للمنجنيق تشعل النار في حشود الوحوش فور الاصطدام.", "تتطلب منجنيقاً وعمال بناء؛ البراميل تُستهلك مع كل قذيفة يتم إطلاقها.", "دفاع" } },
    { "castle",         { "قلعة المملكة / المركز", "ترفع مستوى المملكة وتفتح أدوات وجيوشاً ومنشآت دفاعية متطورة.", "افتح تقنية الحجر والحديد أولاً ثم ادفع تكلفة الترقية للعمال.", "بناء" } },
    { "campfire",       { "موقد المخيم", "قلب المملكة ونقطة البداية الأساسية للتوسع وبناء المستوطنة.", "أمّن المجندين والأدوات والدفاعات على الجانبين قبل التوغل في البرية.", "بناء" } },
    { "border",         { "حدود المملكة", "تحدد خط التوسع الخارجي والمناطق الخاضعة لحماية المملكة.", "إمكانية البناء تتحدد بالمحيط الآمن؛ علامة الحدود ليست جداراً دفاعياً.", "بناء" } },
    { "beggarcamp",     { "مخيم المشردين", "مخيم في البرية يتجمع فيه المشردون في انتظار عملات الملك الذهبية.", "إياك وقطع الأشجار الملاصقة للمخيم مباشرة وإلا فسيختفي نهائياً.", "سكان" } },
    { "beggar",         { "مشرد", "يأخذ عملة ذهبية ليصبح مواطناً عاطلاً ومستعداً لحمل أي أداة متاحة.", "التجنيد يجعله مواطناً فقط؛ يحتاج لأقواس أو مطارق أو مناجل للعمل.", "سكان" } },
    { "citizenhouse",   { "دار المواطنين", "تُبنى فوق مخيمات المشردين السابقة لتجنيد المواطنين بالذهب قرب الأسوار.", "يتطلب التجنيد دفع عملات للمنزل؛ السكان هنا لا يلتقطون العملات الساقطة.", "سكان" } },
    { "bow",            { "قوس الرماية", "يحمله المواطن العاطل ليصبح رامياً يمارس الصيد والحراسة والقتال.", "مخزون الأقواس يُحسب بشكل مستقل عن الرماة؛ الفائض ينتظر على الرفوف.", "أدوات" } },
    { "hammer",         { "مطرقة البناء", "يحملها المواطن ليصبح عامل بناء يشيّد ويصلح ويشغل أسلحة الحصار.", "احتفظ بعدد كافٍ من العمال لإصلاح الجدران بسرعة خلال هجمات القمر الدموي.", "أدوات" } },
    { "scythe",         { "منجل الفلاحة", "يحمله المواطن ليصبح مزارعاً يزرع المحاصيل لجني أموال طائلة من الذهب.", "يتطلب مزارع قريبة من الماء؛ شراء المناجل وحدها لا يجلب أي عملات.", "أدوات" } },
    { "pike",           { "رمح المقاتل", "يحمله المواطن ليصبح حامل رمح يدافع عن الأسوار ويصطاد السمك نهاراً.", "الرماح تتكسر أثناء المعارك العنيفة؛ زوّد رفوف الأدوات بالرماح بانتظام.", "أدوات" } },
    { "shield",         { "درع الفارس", "يُشترى لتجنيد فارس يقود كتيبة مقاتلين لحماية وتأمين أطراف المملكة.", "الدرع يتيح للفارس جمع ما يصل إلى 4 رماة وتشكيل فرقة هجومية.", "جيش" } },
    { "sword",          { "سيف النبيل", "يرقي الفارس إلى مقاتل مدرع عالي التحمل يقود الخطوط الأمامية.", "يتطلب وجود فارس سابق؛ يضاعف متانة الدروع والصمود في المعارك.", "جيش" } },
    { "farmhouse",      { "المزرعة", "مركز عمل واستقرار المزارعين؛ يعزز إنتاجية المحاصيل وجمع العملات.", "ترقيتها للمستوى الثاني تتيح مبيت المزارعين بالحقل ليلاً دون رجوع.", "اقتصاد" } },
    { "bank",           { "خزينة القلعة / المصرفي", "إيداع فائض العملات بأمان في القلعة وجني فوائد مالية يومية متراكمة.", "وفّر العملات في الأيام الهادئة للاستفادة منها خلال الشتاء القاسي.", "اقتصاد" } },
    { "chest",          { "صندوق الكنز", "صندوق بري يفتحه الملك للحصول على دفعة سخية من العملات أو الجواهر.", "غنيمة لمرة واحدة؛ افتحها مبكراً لتسريع وتيرة النمو وبناء المملكة.", "اقتصاد" } },
    { "quarry",         { "محراب الحجر", "يفتح تقنية العصر الحجري لترقية الجدران والأبراج والقلعة إلى الحجر.", "يفتح جدراناً حجرية متينة تصمد بسهولة أمام موجات الوحوش الأولى.", "تقنية" } },
    { "mine",           { "محراب الحديد", "يفتح تقنية العصر الحديدي لتشييد أقوى الجدران والأبراج المصفحة.", "ضروري جداً لأعلى ترقيات المملكة وتصنيع القنابل وتحصين الثغور.", "تقنية" } },
    { "statuearcher",   { "تمثال الرماة", "يزيد دقة تصويب جميع الرماة إلى أقصى حد في الصيد والمعارك.", "فعّله قبل هجوم القمر الدموي للقضاء على الوحوش السريعة بدقة.", "تماثيل" } },
    { "statueworker",   { "تمثال البنائين", "يقوي متانة الجدران وصمودها لتتحمل ضربات متواصلة من أعتى الوحوش.", "تعزيز دفاعي حاسم في الجزر المتقدمة عند ظهور الوحوش العملاقة واللصوص.", "تماثيل" } },
    { "statuefarmer",   { "تمثال المزارعين", "يرفع إنتاجية الحقول ويزيد سعة المزارع لإنتاج كميات هائلة من الذهب.", "يملأ خزينة المملكة بسرعة فائقة خلال فصلي الربيع والصيف.", "تماثيل" } },
    { "statueknight",   { "تمثال الفرسان", "يمنح الفرسان هجوماً اندفاعياً ساحقاً يمزق صفوف الوحوش المتقدمة.", "يحول الكتائب الدفاعية إلى قوة ضاربة تكتسح جموع الأعداء.", "تماثيل" } },
    { "horse",          { "الحصان العادي", "ممتطى متوازن في السرعة وطاقة التحمل، يتغذى على العشب لاستعادة طاقته.", "اركض باعتدال ودعه يرعى بانتظام ليكون جاهزاً عند هجوم الوحوش المفاجئ.", "ممتطيات" } },
    { "griffin",        { "العقاب الخرافي (الغريفين)", "يأكل في أي مكان لاستعادة طاقته ويرفرف بأجنحته لدفع الوحوش للخلف.", "أفضل ممتطى متعدد المهام؛ ادفع الأعداء بعيداً عن الجدران لحماية القوات.", "ممتطيات" } },
    { "stag",           { "الأيل الملكي", "فائق السرعة داخل الغابات ويجذب الغزلان البرية خلفه نحو الرماة.", "سُق الغزلان نحو رماة المملكة في البداية لجني أرباح طائلة بسرعة.", "ممتطيات" } },
    { "bear",           { "الدب العظيم", "يهاجم أثناء الركض ويفترس الحيوانات ووحوش الجشع بضربات مباشرة.", "قوة هجومية متميزة؛ راقب مستوى تعبه حتى لا تتوقف فجأة أمام الأعداء.", "ممتطيات" } },
    { "lizard",         { "السلمندر الناري", "ينفث ألسنة لهب حارقة تحول الأعداء الأرضيين على طول المسار إلى رماد.", "يستعيد طاقته بالتشمس نهاراً؛ احذر من قلة طاقته أثناء الليل والشتاء.", "ممتطيات" } },
    { "unicorn",        { "وحيد القرن", "ممتطى اقتصادي خيالي ينتج 3 عملات ذهبية في كل مرة يرعى فيها العشب.", "إنتاج العملات يخضع لفترة انتظار؛ لا ينتج العملات في الشتاء لانعدام العشب.", "ممتطيات" } },
    { "warhorse",       { "حصان الحرب", "يمنح درعاً سحرياً يحمي جميع الحلفاء المحيطين من كافة أشكال الضرر.", "فعّل الدرع عند انهيار السور لإنقاذ الملك والكتائب من الهلاك المحقق.", "ممتطيات" } },
    { "undeadhorse",    { "حصان الموتى", "يمتلك طاقة تحمل فائقة وسرعة عالية فوق الأراضي المقفرة والوعرة.", "استهلاكه للطاقة قليل للغاية؛ مثالي للدوريات وتفقد الجبهات المتباعدة.", "ممتطيات" } },
    { "wolf",           { "الذئب الضاري", "مفترس شرس يقفز بهجمات انقضاض متتالية لتمزيق الوحوش الأرضية.", "يعوي تحت ضوء القمر خارج الغابة ليستعيد طاقة تحمله على الفور.", "ممتطيات" } },
    { "sleipnir",       { "سليبنير الأسطوري", "حصان خارق يندفع بسرعة جنونية مخلفاً وراءه أثراً من النيران المشتعلة.", "يخترق صفوف الأعداء المتراصة ويحرق الملاحقين بلهيبه الناري.", "ممتطيات" } },
    { "kelpie",         { "الكيلبي المائي", "يدفع الأعداء بأمواج عاتية بالدفء، ويستدعي جداراً جليدياً في الشتاء.", "يشرب من مياه البرك أو شاطئ البحر ليستعيد طاقة تحمله في ثوانٍ.", "ممتطيات" } },
    { "goldenboar",     { "الخنزير الذهبي", "يحفر الأرض ليستعيد طاقته ويستخرج العملات ويخصب الحقول الزراعية.", "لا يعتمد على العشب؛ ممتطى مذهل يمنحك الطاقة حتى في جليد الشتاء القاسي.", "ممتطيات" } },
    { "portal",         { "بوابة الوحوش", "بوابة سحرية يخرج منها الوحوش ليلاً؛ مهاجمتها تستدعي انتقاماً عنيفاً.", "احشد أفضل الجيوش والرماة قبل شن الهجوم لتدمير البوابة.", "تهديدات" } },
    { "cave",           { "كهف الجرف (العرين)", "المقر الرئيسي لجيش الوحوش بالجزيرة؛ تفجيره بالقنبلة يطهر الجزيرة نهائياً.", "يتطلب قنبلة وعمال بناء وفرسان مرافقة؛ اهرب فوراً بعد إشعال الفتيل.", "تهديدات" } },
    { "greed",          { "وحش الجشع (غريد)", "المشاة الأساسيون لجيش الوحوش؛ يسرقون العملات والأدوات ويسقطون التيجان.", "ضعفاء أمام رماة الأسهم، لكن خطرهم يتعاظم عند هجومهم في أسراب كبيرة.", "تهديدات" } },
    { "maskedgreed",    { "الوحش المقنع", "يرتدي أقنعة خشبية أو حجرية تمتص ضربات السهام الأولى بصلابة.", "تحتاج أقنعتهم لضربات متتالية أو صخور منجنيق لتحطيمها وقتلهم.", "تهديدات" } },
    { "floater",        { "الوحش الطائر (فلوتر)", "وحش مجنح يحلق فوق الأسوار لخطف المقاتلين والمواطنين من الداخل.", "يتطلب أبراجاً مسقوفة أو باليستا لإسقاطه قبل وصوله للأهالي.", "تهديدات" } },
    { "breeder",        { "الوحش العملاق (بريدر)", "عملاق ضخم يضرب الجدران بقوة هائلة ويتقيأ وحوشاً صغيرة باستمرار.", "قد يلتقط صخور المنجنيق ليعيد رميها؛ احرقه بالنيران وركز عليه السهام.", "تهديدات" } },
    { "crownstealer",   { "سارق التاج", "وحش فائق السرعة يقفز فوق الأسوار متجهاً مباشرة نحو رأس الملك لسرقة تاجه.", "ابقَ خلف صفوف الرماة الكثيفة عند ظهوره ولا تقف منفرداً قرب السور.", "تهديدات" } },
    { "hermitdemolisher", { "ناسك الهدم", "يحول البرج المؤهل إلى منصة هدم تقصف الأعداء.", "مفيد لصد الموجات الكثيفة وحصار أراضي الفراعنة.", "مميز" } },
    { "statuejavelin",  { "تمثال رماة الرمح", "يعزز قوة ومدى رماة الرمح في أراضي الفراعنة.", "فعّله قبل الليالي الصحراوية العنيفة.", "تماثيل" } },
    { "javelin",        { "رمح الصيد والقتال", "يجند المواطن ليصبح رامي رمح يخترق الأعداء.", "ممتاز مع الرماة لحماية الأسوار.", "أدوات" } },
    { "papyrus",        { "لفافة البردي", "تمنح العمال والمزارعين ترقية البردي في أراضي الفراعنة.", "وزّعها على عمالك لتعزيز الاقتصاد والبناء.", "أدوات" } },
    { "camel",          { "جمل الصحراء", "ممتطى صحراوي صبور يتمتع بقدرة تحمل عالية.", "مثالي لقطع الجزر الواسعة في أراضي الفراعنة.", "ممتطيات" } },
    { "crocodile",      { "تمساح النيل", "مفترس شرس يلتهم الأعداء بهجمات قريبة ساحقة.", "فعّل هجومه عندما يتجمع الأعداء أمام السور.", "ممتطيات" } },
    { "blackcat",       { "القط الأسود المقدس", "قط معبد سريع ورشيق يندفع ببراعة وسط المخاطر.", "رائع للاستطلاع السريع بين أطراف المملكة.", "ممتطيات" } },
    { "scarab",         { "الجعران المقدس", "خنفساء شمسية مدرعة تطلق طاقة لدحر الطمع.", "استخدم قدرتها أثناء ازدحام الوحوش على السور.", "ممتطيات" } },
    { "scorpion",       { "عقرب الصحراء", "ممتطى سام يضرب الأعداء بذيله المدرع.", "ممتاز لحماية الأسوار الخارجية ليلاً.", "ممتطيات" } },
    { "egyptchariot",   { "العربة المصرية", "عربة حربية ملكية مصممة للاقتحام السريع في الصحراء.", "عظيمة للتنقل السريع ودعم الجبهتين.", "ممتطيات" } },
    { "skeletonhorse",  { "الحصان الهيكلي", "جواد هيكلي لا يكل بقدرة تحمل صحراوية طويلة.", "يوفّر حركة ثابتة دون استنزاف سريع للقدرة.", "ممتطيات" } },
    { "lurker",         { "المتربص", "وحش كمين في أراضي الفراعنة يختبئ بين الأشجار.", "اقطع الأشجار القريبة من الأسوار لكشف كمائنه.", "تهديدات" } }
};

static const std::unordered_map<std::string, KoCatalogInfo> kKoCatalog = {
    { "hermitfire",     { "화염 은둔자", "적합한 궁수 탑을 화염 탑으로 개조합니다.", "개조된 탑은 일꾼이 조작해야 합니다.", "특수" } },
    { "hermitknight",   { "기사 은둔자", "적합한 궁수 탑을 추가 부대 모집 탑으로 개조합니다.", "모집 지점이 추가되며 자동 승급되지는 않습니다.", "특수" } },
    { "hermitbaker",    { "제빵 은둔자", "적합한 궁수 탑을 빵집으로 개조하여 난민을 유인합니다.", "빵을 구매해 난민을 유인하고 먹기 전에 코인으로 모집할 수 있습니다.", "특수" } },
    { "hermitballista", { "발리스타 은둔자", "적합한 궁수 탑을 대형 발리스타 탑으로 개조합니다.", "궁수 대신 일꾼이 탑을 조작합니다.", "특수" } },
    { "hermithorn",     { "나팔 은둔자", "적합한 성벽을 전쟁 나팔 성벽으로 개조합니다.", "나팔을 불면 병력이 한쪽으로 집중되므로 반대편 방어에 주의하세요.", "특수" } },
    { "hermitstable",   { "마구간 은둔자", "적합한 농가를 마구간으로 개조해 탈것을 관리합니다.", "농가가 대체되므로 농업 수익 감소를 고려해야 합니다.", "특수" } },
    { "wall",           { "성벽", "지상 적을 저지하여 시민을 보호합니다. 비행 적은 넘어올 수 있습니다.", "업그레이드에는 일꾼이 필요하며 야간 공사는 방어를 약화시킵니다.", "방어" } },
    { "hornwall",       { "전쟁 나팔 성벽", "나팔을 불어 군대를 집결시켜 집중 방어합니다.", "반대편 방어선을 확인하세요. 나팔은 병력 수를 늘려주지 않습니다.", "방어" } },
    { "tower",          { "궁수 탑", "궁수가 안전한 높은 위치에서 적을 사격할 수 있습니다.", "탑에 배치된 궁수는 지상 순찰 및 사냥 임무에서 제외됩니다.", "방어" } },
    { "firetower",      { "화염 탑", "일꾼이 조작하여 화염 투사체를 발사해 적 웨이브를 태웁니다.", "화염 은둔자와 일꾼이 필요하며 궁수가 탑승하지 않습니다.", "방어" } },
    { "ballista",       { "발리스타 탑", "일꾼이 조작하는 공성 무기로 적 대열을 관통합니다.", "발리스타 은둔자가 필요하며 대규모 적 무리에 효과적입니다.", "방어" } },
    { "catapult",       { "투석기", "일꾼이 조작하여 바위를 던져 적 무리를 분쇄합니다.", "조작 위치를 보호하세요. 기름통을 구매하여 화염 피해를 줄 수 있습니다.", "방어" } },
    { "barrel",         { "기름통 (화염 배럴)", "투석기용 탄약으로 충돌 시 그리드 무리에 불을 붙입니다.", "투석기와 일꾼이 필요하며 발사당 소모됩니다.", "방어" } },
    { "castle",         { "성 / 마을 중심", "왕국의 등급을 올려 새로운 도구, 부대, 방어 시설을 개방합니다.", "석재/철기 기술을 먼저 해금한 후 업그레이드 비용을 지불하세요.", "건설" } },
    { "campfire",       { "모닥불 (초기 본부)", "왕국의 심장이자 초기 성장의 기초입니다.", "양쪽 방어선과 도구를 먼저 확보한 후 외부로 확장하세요.", "건설" } },
    { "border",         { "왕국 국경", "왕국 영토와 방어선의 현재 최전방을 표시합니다.", "벌목과 안전 확보 상태에 따라 확장이 결정됩니다.", "건설" } },
    { "beggarcamp",     { "난민 캠프", "야생에서 난민이 생성되어 군주의 코인을 기다립니다.", "캠프 바로 옆의 나무를 벌목하면 캠프가 영구히 소멸합니다.", "인구" } },
    { "beggar",         { "난민", "코인을 주면 무직 시민이 되어 도구를 장착할 준비를 합니다.", "모집만으로는 직업이 지정되지 않으며 도구가 필요합니다.", "인구" } },
    { "citizenhouse",   { "시민의 집", "구 난민 캠프 터에 지어져 성벽 근처에서 유료로 시민을 모집합니다.", "집에 비용을 지불해야 하며 바닥의 코인은 줍지 않습니다.", "인구" } },
    { "bow",            { "활 도구", "무직 시민이 주워 사냥과 방어를 담당하는 궁수가 됩니다.", "장착된 궁수와 별도로 랙에 보관된 도구 수가 표시됩니다.", "도구" } },
    { "hammer",         { "망치 도구", "무직 시민이 주워 건설, 수리, 공성 무기를 조작하는 일꾼이 됩니다.", "붉은 달 공습 시 성벽을 신속히 수리할 충분한 일꾼을 확보하세요.", "도구" } },
    { "scythe",         { "낫 도구", "무직 시민이 주워 농작물을 재배해 많은 코인을 수확하는 농부가 됩니다.", "물 웅덩이가 있는 농가가 필요하며 낫만으로는 코인을 얻지 못합니다.", "도구" } },
    { "pike",           { "창 도구", "무직 시민이 주워 성벽을 방어하고 낮에는 낚시로 코인을 생산합니다.", "격렬한 전투 중 창이 부러지므로 주기적으로 보충해야 합니다.", "도구" } },
    { "shield",         { "방패 도구 (종사)", "호위 부대를 이끄는 종사를 모집하기 위해 구매합니다.", "종사는 최대 4명의 궁수를 소집하여 공격 부대를 편성합니다.", "군사" } },
    { "sword",          { "기사 장비", "기존 종사를 중무장한 기사로 승급시킵니다.", "종사가 필요하며 방패 내구도와 생존력을 크게 향상시킵니다.", "군사" } },
    { "farmhouse",      { "농가", "농부들이 주변 농경지를 경작할 수 있도록 지원하는 거점입니다.", "2단계 수차로 업그레이드하면 농부들이 야간에도 현장에 머무릅니다.", "경제" } },
    { "bank",           { "은행가", "성 금고에 잉여 코인을 안전하게 보관하고 매일 이자를 지급합니다.", "평화로운 날에 저축하여 붉은 달과 겨울에 대비하세요.", "경제" } },
    { "chest",          { "보물 상자", "군주가 열면 풍성한 코인이나 보석을 획득할 수 있는 야생 상자입니다.", "1회성 수집품으로 초반 성장을 위해 일찍 여는 것이 유리합니다.", "탐험" } },
    { "quarry",         { "석재 신단", "성벽, 탑, 성채를 석재 등급으로 올리는 기술을 해금합니다.", "일반 그리드 웨이브를 쉽게 막아내는 3~4단계 석벽이 열립니다.", "기술" } },
    { "mine",           { "철기 신단", "파괴 불가능에 가까운 철제 방어벽과 높은 탑 기술을 해금합니다.", "최고급 왕국 업그레이드, 대장간, 요새 구축에 필수적입니다.", "기술" } },
    { "statuearcher",   { "궁수 석상", "모든 궁수의 명중률을 높여 사냥과 전투 화력을 극대화합니다.", "붉은 달 전에 활성화하여 질주하는 적들을 빠르게 제압하세요.", "석상" } },
    { "statueworker",   { "일꾼 석상", "성벽의 내구도를 강화하여 지속적인 타격을 견디게 합니다.", "브리더와 왕관 도둑이 등장하는 후반 섬에서 필수적인 방어 버프입니다.", "석상" } },
    { "statuefarmer",   { "농부 석상", "활성화된 모든 농장의 수확량과 농경지 수용력을 늘립니다.", "봄과 여름 동안 왕국 금고를 빠르게 채워줍니다.", "석상" } },
    { "statueknight",   { "기사 석상", "기사에게 적의 대열을 꿰뚫는 강력한 돌진 공격 능력을 부여합니다.", "단순한 방어 부대를 적을 격퇴하는 타격대로 변화시킵니다.", "석상" } },
    { "horse",          { "기본 말", "속도와 지구력이 균형 잡힌 기본 탈것으로 풀을 뜯어 회복합니다.", "필요할 때만 질주하고 적의 습격에 대비해 체력을 남겨두세요.", "탈것" } },
    { "griffin",        { "그리핀", "어디서나 음식을 먹어 체력을 회복하며 날갯짓으로 적을 밀쳐냅니다.", "성벽 앞에서 날개를 퍼덕여 부대를 보호할 수 있는 최고의 만능 탈것입니다.", "탈것" } },
    { "stag",           { "수사슴", "숲속에서 매우 빠르며 야생 사슴을 매혹하여 궁수 앞으로 유인합니다.", "초반에 사슴을 몰아 궁수에게 사냥하게 함으로써 큰돈을 벌 수 있습니다.", "탈것" } },
    { "bear",           { "거대 곰", "질주 중 전방을 공격하여 동물과 그리드를 직접 처치합니다.", "공격력이 뛰어나지만 피로도를 주시하여 적 앞에서 멈추지 마세요.", "탈것" } },
    { "lizard",         { "불도마뱀", "바닥에 지속 화염을 뿜어 지상 적들을 잿더미로 만듭니다.", "낮 동안 일광욕으로 체력을 회복하며 밤과 겨울에는 주의가 필요합니다.", "탈것" } },
    { "unicorn",        { "유니콘", "풀을 뜯을 때마다 코인 3개를 뱉어내는 뛰어난 경제형 탈것입니다.", "코인 생산에 쿨다운이 있으며 겨울에는 풀이 없어 코인을 얻지 못합니다.", "탈것" } },
    { "warhorse",       { "군마", "주변 아군에게 모든 피해를 방어하는 보호 오라를 부여합니다.", "성벽이 무너졌을 때 오라를 켜서 왕관과 부대를 보호하세요.", "탈것" } },
    { "undeadhorse",    { "언데드 말", "황량한 대지에서 뛰어난 속도와 높은 지구력을 가진 탈것입니다.", "체력 소모가 적어 방어선을 넓게 순찰하기에 이상적입니다.", "탈것" } },
    { "wolf",           { "다이어울프", "지상 적에게 사나운 연속 도약 공격을 퍼붓는 포식자입니다.", "숲 밖의 달빛 아래서 포효하면 체력이 회복됩니다.", "탈것" } },
    { "sleipnir",       { "슬레이프니르", "전방으로 고속 돌진하며 뒤에 불타는 궤적을 남기는 신화의 말입니다.", "적의 포위망을 뚫고 지나가며 추격자를 태우기에 훌륭합니다.", "탈것" } },
    { "kelpie",         { "켈피", "따뜻한 계절에는 파도로 적을 밀어내고 겨울에는 얼음벽을 소환합니다.", "물웅덩이나 강가에서 물을 마시면 즉시 지구력을 회복합니다.", "탈것" } },
    { "goldenboar",     { "황금 멧돼지", "땅을 파서 지구력을 회복하며 코인을 캐내고 농경지를 비옥하게 합니다.", "풀에 의존하지 않으므로 황량한 겨울에도 훌륭하게 달릴 수 있습니다.", "탈것" } },
    { "portal",         { "그리드 포털", "밤마다 적을 생성하는 차원문입니다. 공격하면 거센 보복이 시작됩니다.", "공격하기 전에 최고급 부대와 충분한 궁수를 집결시키세요.", "위협" } },
    { "cave",           { "절벽 동굴 (본거지)", "섬 내 그리드 군단의 본거지입니다. 폭탄을 호위해 터뜨리면 섬이 정화됩니다.", "폭탄 공방, 일꾼, 호위 기사가 필요하며 폭파 후에는 신속히 탈출해야 합니다.", "위협" } },
    { "greed",          { "그리드링", "그리드 군단의 기본 보병으로 바닥의 코인과 도구를 훔칩니다.", "궁수의 일제 사격에 약하지만 대규모로 몰려오면 위험합니다.", "위협" } },
    { "maskedgreed",    { "가면 그리드", "나무나 돌 가면을 써서 초반 화살을 튕겨내는 중장갑 변종입니다.", "갑옷을 깨뜨리려면 여러 번의 타격이나 투석기 돌이 필요합니다.", "위협" } },
    { "floater",        { "비행체 (플로터)", "성벽을 넘어 날아와 주둔 중인 시민을 납치하는 날개 달린 괴물입니다.", "마을 안쪽으로 오기 전에 지붕 있는 탑이나 발리스타로 격추해야 합니다.", "위협" } },
    { "breeder",        { "브리더 (거인)", "성벽을 강력한 힘으로 들이받고 새로운 소형 괴물을 뱉어냅니다.", "투석기 바위를 잡아 되던지기도 하므로 화염과 집중 사격으로 처치하세요.", "위협" } },
    { "crownstealer",   { "왕관 도둑", "성벽을 뛰어넘어 군주의 왕관만을 노리고 돌진하는 민첩한 암살자입니다.", "등장 시 성벽에 홀로 접근하지 말고 조밀한 궁수 대열 뒤에 머무르세요.", "위협" } },
    { "hermitdemolisher", { "파괴자 은둔자", "적합한 탑을 공성 파괴 구조물로 개조합니다.", "파라오의 땅 후반 대규모 공세 방어에 유용합니다.", "특수" } },
    { "statuejavelin",  { "투창병 석상", "투창병의 사거리와 관통 화력을 강화합니다.", "사막의 맹공 전에 활성화해 전선을 강화하세요.", "석상" } },
    { "javelin",        { "투창 도구", "시민을 관통 원거리 공격이 가능한 투창병으로 전직시킵니다.", "궁수와 함께 전방 화력망을 구성하기 좋습니다.", "도구" } },
    { "papyrus",        { "파피루스 두루마리", "일꾼과 농부에게 파라오의 땅 특수 강화 효과를 부여합니다.", "활동 중인 일꾼과 농부에게 보급해 생산력을 높이세요.", "도구" } },
    { "camel",          { "낙타", "사막 환경에 적응해 높은 지구력을 지닌 탈것입니다.", "넓은 파라오의 땅 섬을 횡단할 때 안정적입니다.", "탈것" } },
    { "crocodile",      { "악어", "강력한 근접 돌진 공격으로 적을 제압하는 나일강의 포식자입니다.", "성벽 밖 적 무리 앞에서 능력을 발동하세요.", "탈것" } },
    { "blackcat",       { "검은 고양이", "민첩하게 질주하고 위기를 돌파하는 신전의 수호 고양이입니다.", "넓은 사막 지형 정찰과 기동에 이상적입니다.", "탈것" } },
    { "scarab",         { "스카라베", "태양의 힘을 방출해 그리드를 밀어내는 갑주 투구풍뎅이입니다.", "성벽에 적이 몰릴 때 능력을 사용하세요.", "탈것" } },
    { "scorpion",       { "전갈", "꼬리 일격으로 적을 타격하는 사막의 맹독 전갈 탈것입니다.", "전방 성벽 외곽 방어 지원에 뛰어납니다.", "탈것" } },
    { "egyptchariot",   { "이집트 전차", "사막을 고속으로 질주하며 돌격하는 왕실 전투 전차입니다.", "평지에서 양쪽 전선을 빠르게 지원하기 좋습니다.", "탈것" } },
    { "skeletonhorse",  { "해골 말", "끈기 있는 지구력을 지닌 파라오의 땅 언데드 군마입니다.", "거친 사막에서도 안정적인 기동력을 유지합니다.", "탈것" } },
    { "lurker",         { "러커 (매복자)", "나무 뒤에 숨어 기습하는 파라오의 땅 신종 그리드입니다.", "성벽 근처 위험한 숲을 정리해 매복을 차단하세요.", "위협" } }
};

void InitCatalog() {
    std::call_once(s_catalogInitFlag, []() {
        size_t count = sizeof(kRawItems) / sizeof(kRawItems[0]);
        s_entries.clear();
        s_entries.reserve(count);
        s_keyIndex.clear();

    for (size_t i = 0; i < count; i++) {
        const auto& r = kRawItems[i];
        CatalogEntry e;
        e.key = r.key;
        e.name = r.name;
        e.nameZh = r.nameZh;
        e.description = r.description;
        e.descriptionZh = r.descriptionZh;
        e.advice = r.advice;
        e.adviceZh = r.adviceZh;
        e.category = r.category;
        e.categoryZh = r.categoryZh;

        auto itKo = kKoCatalog.find(r.key);
        if (itKo != kKoCatalog.end()) {
            e.nameKo = itKo->second.name;
            e.descriptionKo = itKo->second.desc;
            e.adviceKo = itKo->second.advice;
            e.categoryKo = itKo->second.category;
        } else {
            e.nameKo = r.name;
            e.descriptionKo = r.description;
            e.adviceKo = r.advice;
            e.categoryKo = r.category;
        }

        auto itAr = kArCatalog.find(r.key);
        if (itAr != kArCatalog.end()) {
            e.nameAr = itAr->second.name;
            e.descriptionAr = itAr->second.desc;
            e.adviceAr = itAr->second.advice;
            e.categoryAr = itAr->second.category;
        } else {
            e.nameAr = r.name;
            e.descriptionAr = r.description;
            e.adviceAr = r.advice;
            e.categoryAr = r.category;
        }

        s_entries.push_back(e);
        s_keyIndex[r.key] = i;
    }
    });
}


const std::vector<CatalogEntry>& GetCatalogEntries() {
    InitCatalog();
    return s_entries;
}

const CatalogEntry* FindCatalogEntry(const std::string& key) {
    InitCatalog();
    auto it = s_keyIndex.find(key);
    if (it != s_keyIndex.end()) {
        return &s_entries[it->second];
    }
    return nullptr;
}

const CatalogEntry* ResolveCatalogByName(const std::string& rawName) {
    InitCatalog();
    std::string lower = rawName;
    std::transform(lower.begin(), lower.end(), lower.begin(), ::tolower);

    // Exact or substring matchers
    if (lower.find("wall") != std::string::npos) {
        if (lower.find("horn") != std::string::npos) return FindCatalogEntry("hornwall");
        return FindCatalogEntry("wall");
    }
    if (lower.find("tower") != std::string::npos) {
        if (lower.find("ballista") != std::string::npos) return FindCatalogEntry("ballista");
        if (lower.find("fire") != std::string::npos) return FindCatalogEntry("firetower");
        return FindCatalogEntry("tower");
    }
    if (lower.find("beggar") != std::string::npos || lower.find("camp") != std::string::npos) {
        if (lower.find("camp") != std::string::npos) return FindCatalogEntry("beggarcamp");
        return FindCatalogEntry("beggar");
    }
    if (lower.find("portal") != std::string::npos) {
        if (lower.find("cliff") != std::string::npos || lower.find("cave") != std::string::npos) return FindCatalogEntry("cave");
        return FindCatalogEntry("portal");
    }
    if (lower.find("statue") != std::string::npos) {
        if (lower.find("archer") != std::string::npos) return FindCatalogEntry("statuearcher");
        if (lower.find("worker") != std::string::npos || lower.find("builder") != std::string::npos) return FindCatalogEntry("statueworker");
        if (lower.find("farmer") != std::string::npos) return FindCatalogEntry("statuefarmer");
        if (lower.find("knight") != std::string::npos) return FindCatalogEntry("statueknight");
        if (lower.find("javelin") != std::string::npos) return FindCatalogEntry("statuejavelin");
        return FindCatalogEntry("statuearcher");
    }
    if (lower.find("hermit") != std::string::npos || lower.find("cabin") != std::string::npos) {
        if (lower.find("fire") != std::string::npos) return FindCatalogEntry("hermitfire");
        if (lower.find("horn") != std::string::npos) return FindCatalogEntry("hermithorn");
        if (lower.find("baker") != std::string::npos) return FindCatalogEntry("hermitbaker");
        if (lower.find("ballista") != std::string::npos) return FindCatalogEntry("hermitballista");
        if (lower.find("stable") != std::string::npos) return FindCatalogEntry("hermitstable");
        if (lower.find("demolisher") != std::string::npos) return FindCatalogEntry("hermitdemolisher");
        return FindCatalogEntry("hermitfire");
    }
    if (lower.find("steed") != std::string::npos || lower.find("horse") != std::string::npos || lower.find("mount") != std::string::npos ||
        lower.find("griffin") != std::string::npos || lower.find("stag") != std::string::npos || lower.find("bear") != std::string::npos ||
        lower.find("lizard") != std::string::npos || lower.find("unicorn") != std::string::npos || lower.find("warhorse") != std::string::npos ||
        lower.find("wolf") != std::string::npos || lower.find("fenrir") != std::string::npos || lower.find("sleipnir") != std::string::npos ||
        lower.find("kelpie") != std::string::npos || lower.find("boar") != std::string::npos || lower.find("gullinbursti") != std::string::npos ||
        lower.find("undead") != std::string::npos || lower.find("spooky") != std::string::npos || lower.find("camel") != std::string::npos ||
        lower.find("crocodile") != std::string::npos || lower.find("cat") != std::string::npos || lower.find("scarab") != std::string::npos ||
        lower.find("scorpion") != std::string::npos || lower.find("chariot") != std::string::npos || lower.find("skeleton") != std::string::npos) {
        if (lower.find("griffin") != std::string::npos) return FindCatalogEntry("griffin");
        if (lower.find("stag") != std::string::npos || lower.find("deer") != std::string::npos) return FindCatalogEntry("stag");
        if (lower.find("bear") != std::string::npos) return FindCatalogEntry("bear");
        if (lower.find("lizard") != std::string::npos) return FindCatalogEntry("lizard");
        if (lower.find("unicorn") != std::string::npos) return FindCatalogEntry("unicorn");
        if (lower.find("warhorse") != std::string::npos) return FindCatalogEntry("warhorse");
        if (lower.find("skeleton") != std::string::npos) return FindCatalogEntry("skeletonhorse");
        if (lower.find("undead") != std::string::npos || lower.find("spooky") != std::string::npos) return FindCatalogEntry("undeadhorse");
        if (lower.find("wolf") != std::string::npos || lower.find("fenrir") != std::string::npos) return FindCatalogEntry("wolf");
        if (lower.find("sleipnir") != std::string::npos) return FindCatalogEntry("sleipnir");
        if (lower.find("kelpie") != std::string::npos) return FindCatalogEntry("kelpie");
        if (lower.find("boar") != std::string::npos || lower.find("gullinbursti") != std::string::npos) return FindCatalogEntry("goldenboar");
        if (lower.find("camel") != std::string::npos) return FindCatalogEntry("camel");
        if (lower.find("crocodile") != std::string::npos) return FindCatalogEntry("crocodile");
        if (lower.find("black") != std::string::npos && lower.find("cat") != std::string::npos) return FindCatalogEntry("blackcat");
        if (lower.find("scarab") != std::string::npos) return FindCatalogEntry("scarab");
        if (lower.find("scorpion") != std::string::npos) return FindCatalogEntry("scorpion");
        if (lower.find("egypt") != std::string::npos && lower.find("chariot") != std::string::npos) return FindCatalogEntry("egyptchariot");
        return FindCatalogEntry("horse");
    }
    if (lower.find("farm") != std::string::npos) return FindCatalogEntry("farmhouse");
    if (lower.find("chest") != std::string::npos) return FindCatalogEntry("chest");
    if (lower.find("mine") != std::string::npos || lower.find("iron") != std::string::npos) return FindCatalogEntry("mine");
    if (lower.find("quarry") != std::string::npos || lower.find("stone") != std::string::npos) return FindCatalogEntry("quarry");
    if (lower.find("castle") != std::string::npos || lower.find("keep") != std::string::npos) return FindCatalogEntry("castle");

    return nullptr;
}
