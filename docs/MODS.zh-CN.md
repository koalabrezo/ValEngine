# 模组

## 制作第一个模组

新建一个文件夹，放入两个文本文件，就能做出一个模组。游戏会运行它，每次保存修改后还会自动重启它。

1. 打开“模组” → “创建”，输入名称，选择模板，点击“创建模组”。
2. 点击“编辑代码”，记事本会打开 `main.lua`。也可以用 VS Code 等其他编辑器。
3. 改几行代码，保存后回到游戏。聊天窗口会提示模组已重新启动。
4. 如果出错，聊天窗口和模组详情页都会显示出错的文件和行号。

```
function on_kill(kill)
    if kill.headshot then
        game.say("Headshot with the " .. kill.weapon)
    end
end
```

想为自己或朋友定制玩法，可以从“实用示例”开始。制作模组无需下载额外工具、编译程序或向项目提交代码。

模组使用 Lua 5.4 编写。用 `local` 声明局部变量，用 `function` 和 `end` 定义函数，用 `if`、`then` 和 `end` 编写条件判断，用 `--` 添加注释。

## 文件夹结构

所有模组都遵循相同的文件结构，方便互相参考。

| 文件 | 说明 |
| --- | --- |
| `mods/my-mod/mod.txt` | 必需。记录模组名称、作者和选项 |
| `mods/my-mod/main.lua` | 必需。包含运行模组的代码 |
| `mods/my-mod/...` | 可放置图片、音效和其他 `.lua` 文件 |

分享模组时，发送整个模组文件夹即可。安装时，将文件夹拖到“模组”页，或放进 `mods` 目录。新安装的模组默认关闭，需手动启用。

每位玩家的设置都保存在 `mods/mods.txt` 中，与模组文件夹分开存放。

请勿分享从游戏文件中提取或制作的任何内容。

## mod.txt 配置文件

```
name = Moon Gravity
author = Your name
version = 1.0
about = High and slow jumps, and a key to dash.
api = 1

# a line like this is a note
number gravity = Gravity | 0.35 | 0.1 | 1
key dash = Dash | H
switch sounds = Sounds | on
choice side = Side of the screen | Right | Left, Right
```

`api` 表示接口版本，目前为 1。在这里定义的选项会自动出现在“模组”页，共有四种类型。

| 选项 | 写法 |
| --- | --- |
| `key` | `key 标识符 = 显示名称`，后面可加默认按键，也可留空 |
| `switch` | `switch 标识符 = 显示名称`，后面填 `on` 或 `off` |
| `number` | `number 标识符 = 显示名称`，后面依次填默认值、最小值和最大值 |
| `choice` | `choice 标识符 = 显示名称`，后面填默认值和用英文逗号分隔的选项列表 |

在代码中，用 `option.gravity` 这样的写法读取选项。按键通过 `on_key` 触发，无需直接读取。

## 事件

在脚本里定义下列同名函数，游戏便会在相应事件发生时调用它们。

| 事件 | 触发时机 |
| --- | --- |
| `on_start()` | 进入场景或修改文件后，模组启动 |
| `on_update(dt)` | 每帧调用。`dt` 为距上一帧经过的实际秒数 |
| `on_draw()` | 每帧调用，用于在游戏画面上绘制内容 |
| `on_step(dt)` | 每秒调用 128 次，`dt` 固定，适合更新自行移动的物体 |
| `on_camera(dt)` | 每帧在所有物体移动后调用，适合用 `camera.set` 实现跟随视角 |
| `on_key(name, down)` | 按下或松开模组按键时触发。`down` 分别为 `true` 或 `false` |
| `on_option(name)` | 玩家更改了选项 |
| `on_shot(shot)` | 玩家的子弹抵达落点。`.x .y .z` 为落点，`.dx .dy .dz` 为飞行方向，`.weapon` 为武器。射向天空时 `.landed` 为 `false`。击中墙壁时 `.nx .ny .nz` 为墙面法线，击中机器人时 `.bot` 为其编号。模组发射的子弹会将 `.extra` 设为 `true` |
| `on_hit(hit)` | 子弹击中机器人。`.damage` 为伤害，`.headshot` 表示是否爆头，`.distance` 为距离，`.killed` 表示是否击杀，`.bot` 为机器人编号 |
| `on_kill(kill)` | 击杀机器人。`.weapon` 为武器，`.headshot` 表示是否爆头，`.wall` 表示是否穿墙，`.distance` 为距离（米），`.streak` 为连杀数，`.bot` 为机器人编号 |
| `on_hurt(damage)` | 机器人击中了玩家 |
| `on_death()` | 玩家阵亡 |
| `on_spawn()` | 玩家重生。之前的机器人会被移除，包括用 `bots.spawn` 生成的机器人 |
| `on_jump()` | 玩家跳起离地 |
| `on_land(speed)` | 玩家落地，`speed` 为落地时的下落速度 |
| `on_weapon(name)` | 玩家切换了手中的武器 |
| `on_reload(name)` | 开始换弹 |
| `on_bot_spawn(id)` | 生成了一个机器人 |
| `on_restart()` | 对局重新开始 |
| `on_message(name, value, from)` | 其他模组调用了 `game.send`，`from` 为发送方的文件夹名 |
| `on_pause()` | 玩家打开菜单。游戏会松开按键，但不会触发 `on_key` |

## 事件发生前的处理

下面三个函数会在对应行为生效前被调用。修改参数表就能改变结果，返回 `false` 则会取消这次行为。

| 函数 | 即将发生的行为 |
| --- | --- |
| `on_fire(shot)` | 武器即将开火。`.bullets` 列表中的每一项代表一颗子弹。`.x .y .z` 为起点，`.dx .dy .dz` 为方向，`.damage` 为伤害倍率（默认 1），`.through` 表示是否能穿透所有墙壁。可以修改、删除或添加子弹，最多 64 颗。另有 `.weapon`、`.spread` 和 `.first`，点射中除首发外的子弹 `.first` 为 `false` |
| `on_damage(hit)` | 玩家的子弹、近战武器或技能即将对机器人造成伤害。可读取 `.damage`、`.bot`、受击前的 `.health`、`.weapon`、`.part`（`"head"`、`"body"` 或 `"leg"`）、`.headshot`、`.distance` 和 `.backstab`。`bots.hurt` 和 `world.explode` 造成的伤害不会触发此函数 |
| `on_shot_at(shot)` | 机器人即将向玩家射击。可读取 `.damage`、`.landed`（原本会打偏时为 `false`）、`.headshot`、`.wall`、`.bot` 和 `.weapon`，以及起点 `.x .y .z` 和目标点 `.dx .dy .dz` |

下面的示例只让爆头造成伤害，并让机器人无法击中你。

```
function on_damage(hit)
    if not hit.headshot then return false end
end

function on_shot_at()
    return false
end
```

## 游戏规则

启用模组后可以用规则调整游戏行为。例如，`rules.set("damage", 2)` 让伤害翻倍，`rules.set("damage", nil)` 则恢复原值。多个模组同时调整同一倍率时，各倍率相乘。

| 函数 | 作用 |
| --- | --- |
| `rules.set(name, value)` | 设置指定规则 |
| `rules.get(name)` | 读取当前模组中这条规则的值 |
| `rules.reset()` | 重置本模组的所有规则 |

下列规则使用倍率，默认值为 1。

| 规则 | 影响 |
| --- | --- |
| `speed` | 玩家移动速度，范围 0.1 到 5 |
| `gravity` | 重力，范围 0.05 到 5 |
| `jump` | 跳跃高度，范围 0.1 到 10 |
| `damage` | 玩家造成的伤害，范围 0 到 100 |
| `headshot` | 爆头伤害，在 `damage` 基础上额外乘以此倍率 |
| `fire_rate` | 射速，范围 0.1 到 10 |
| `recoil` | 后坐力，范围 0 到 5。设为 0 时无后坐力 |
| `spread` | 散布，范围 0 到 10。设为 0 时子弹落在同一点 |
| `reload` | 换弹速度，范围 0.1 到 10 |
| `hurt` | 玩家受到的伤害，范围 0 到 100 |
| `time` | 游戏整体速度，范围 0.05 到 3。鼠标和模组仍按正常速度运行 |
| `fov` | 视野范围，倍率为 0.3 到 1.5 |
| `bot_speed` | 机器人移动速度，范围 0 到 5 |
| `bot_reaction` | 机器人开火前的反应时间，范围 0.05 到 10 |
| `bot_spread` | 机器人射击散布，范围 0 到 10 |
| `bot_respawn` | 机器人重生等待时间，范围 0 到 20 |
| `crouch_height` | 玩家蹲下时的身高，范围 0.3 到 1.25 |
| `crouch_speed` | 蹲下时的移动速度，范围 0.1 到 5 |
| `acceleration` | 玩家加速度，范围 0.05 到 10 |
| `friction` | 玩家减速时的摩擦力，范围 0 到 10。设为 0 时像在冰面上滑行 |
| `air_control` | 空中转向能力，范围 0 到 20 |
| `bot_health` | 机器人的初始生命值，范围 0.01 到 100 |

下列规则使用 `true` 或 `false` 开关。

| 规则 | 影响 |
| --- | --- |
| `infinite_ammo` | 弹匣内的子弹永远不会耗尽 |
| `infinite_reserve` | 备用弹药无限 |
| `invincible` | 玩家免疫伤害 |
| `bots_peaceful` | 机器人不开火 |
| `no_hud` | 隐藏游戏界面，保留模组绘制的内容 |
| `no_crosshair` | 隐藏准星 |
| `no_body` | 从外部视角观察时隐藏玩家模型 |
| `no_banner` | 隐藏击杀徽章并关闭其音效 |
| `mute_weapon` | 关闭玩家的枪声。可在 `on_fire` 中播放自定义音效 |
| `no_weapon` | 隐藏武器和双手 |
| `no_fire` | 禁止开火、瞄准、换弹、切换武器和使用技能 |
| `own_movement` | 由模组控制玩家移动，位置由 `player.drive` 指定 |
| `overlooked` | 机器人会忽略玩家。刚看到玩家或从玩家身边经过的机器人仍可能试探性开火 |

下列规则直接设置数值。

| 规则 | 影响 |
| --- | --- |
| `bots` | 同时在场的机器人数量，范围 0 到 12。训练和死斗模式不适用 |
| `third_person` | 第三人称镜头在玩家身后的距离，单位为厘米，最大 800。设为 0 可关闭 |

## 玩家

位置以厘米为单位，`x` 和 `y` 表示水平坐标，`z` 轴向上。角度以度为单位。

| 函数 | 作用 |
| --- | --- |
| `player.get()` | 返回包含下表所有字段的表 |
| `player.set_health(n)` | 设置生命值，范围 1 到 150。生命值和护甲合并计算 |
| `player.hurt(n)` | 扣除生命值，可能导致玩家阵亡 |
| `player.push(x, y, z)` | 在当前速度上叠加各方向的速度，单位为厘米/秒 |
| `player.teleport(x, y, z)` | 将玩家传送到指定位置 |
| `player.look(yaw, pitch)` | 调整玩家的视角方向 |
| `player.aims_at()` | 返回准星所指机器人的 `id` 和距离，未指向机器人时返回 `nil` |
| `player.drive(x, y, z, vx, vy, vz, on_ground)` | 启用 `own_movement` 后，在 `on_step` 中设置本次更新结束时玩家的位置、速度和着地状态 |
| `player.pose(place, how)` | 在 `on_draw` 中设定从外部观察到的身体姿势，例如坐在物体上或抓住物体 |
| `player.set_speed(n)` | 等同于 `rules.set("speed", n)` |
| `player.set_gravity(n)` | 等同于 `rules.set("gravity", n)` |

`player.get()` 返回以下字段。

| 名称 | 说明 |
| --- | --- |
| `.x .y .z` | 脚下的位置 |
| `.drawn.x .drawn.y .drawn.z` | 当前画面中脚部的平滑位置，消除了两次更新之间的跳动，适合定位镜头和模型 |
| `.eye` | 眼睛所在的 `z` 轴坐标 |
| `.vx .vy .vz` | 各方向的速度 |
| `.speed` | 水平移动速率 |
| `.yaw .pitch` | 视角的水平偏转角和俯仰角 |
| `.recoil_yaw .recoil_pitch` | 后坐力使下一发子弹偏离视线的角度 |
| `.spread` | 在此基础上的散布角度，单位为度 |
| `.health .alive` | 生命值和存活状态 |
| `.on_ground .crouched` | 是否着地、是否蹲下，取值均为 `true` 或 `false` |
| `.weapon` | 当前武器名称 |
| `.ammo .magazine .reserve` | 剩余弹量、弹匣容量和备用弹药量 |
| `.aiming .reloading` | 瞄准进度（0 到 1）和换弹状态（`true` 或 `false`） |

## 武器与镜头

| 函数 | 作用 |
| --- | --- |
| `weapon.list()` | 返回所有武器的名称 |
| `weapon.give(name)` | 装备指定武器。如果尚未从本机《无畏契约》中读取该武器，会返回 `false`。可先在商店中选购一次 |
| `weapon.set_ammo(magazine, reserve)` | 设置弹匣弹量和备用弹药量。省略某项即可保留原值 |
| `weapon.stats(name)` | 返回下表中的武器属性。省略名称时读取当前武器 |
| `weapon.set(name, numbers)` | 在模组启用期间修改属性。每次调用都以默认属性为起点，调用 `weapon.set(name)` 可恢复默认值 |
| `weapon.shoot(x, y, z, dx, dy, dz, how)` | 从指定位置沿指定方向发射一颗子弹。`how` 可包含伤害倍率 `damage`（默认 1）、武器名 `weapon` 和穿墙开关 `through`。不会触发 `on_fire` |
| `camera.get()` | 返回镜头位置 `.x .y .z`、水平偏转角 `.yaw` 和俯仰角 `.pitch` |
| `camera.set(x, y, z, yaw, pitch, fov)` | 将镜头放到任意位置，直至重置。可省略以度为单位的视野角 `fov` |
| `camera.reset()` | 恢复玩家视角 |
| `camera.shake(n)` | 使镜头晃动。1 表示轻微晃动，10 表示剧烈晃动 |

下表列出武器属性。前几项可修改，最后一行的属性只读。

| 名称 | 说明 |
| --- | --- |
| `.head .body .leg` | 近距离命中头部、躯干和腿部的伤害 |
| `.fire_rate` | 每秒发射的子弹数 |
| `.range` | 射程，单位为厘米 |
| `.magazine .reserve` | 弹匣容量和备用弹药量 |
| `.automatic` | 按住射击键可连续开火时为 `true` |
| `.speed` | 持枪时的移动速度倍率，默认值为 1 |
| `.pellets .equip .reload .zoom` | 每次射击的弹丸数、装备耗时（秒）、换弹耗时（秒）和瞄准放大倍率 |

下面的示例让“正义”像机枪一样连发。

```
function on_start()
    weapon.set("Sheriff", {fire_rate = 12, magazine = 100, automatic = true})
end
```

下面的示例让镜头环绕玩家旋转。

```
function on_update()
    local me = player.get()
    local turn = game.time() * 40
    local x, y = util.ahead(turn)
    camera.set(me.x + x * 400, me.y + y * 400, me.z + 250, turn + 180, -25)
end
```

## 机器人

每个机器人都有唯一的 `id`，与事件中提供的编号一致。

| 函数 | 作用 |
| --- | --- |
| `bots.list()` | 返回所有存活的机器人，每项都包含下表列出的字段 |
| `bots.hurt(id, damage)` | 扣除指定机器人的生命值 |
| `bots.set_health(id, n)` | 设置机器人的生命值，最高 10000，可用于制作首领 |
| `bots.push(id, x, y, z)` | 在机器人的当前速度上叠加指定速度 |
| `bots.teleport(id, x, y, z)` | 将机器人传送到指定位置 |
| `bots.stun(id, seconds)` | 在指定秒数内禁止机器人瞄准和射击 |
| `bots.spawn(x, y, z, how)` | 立即生成一个机器人并返回其 `id`，阵亡后不会重生。`how` 可包含 `weapon`、`health` 和 `yaw`。在训练、死斗或已有 32 个机器人时返回 `nil` |
| `bots.remove(id)` | 移除指定机器人 |
| `bots.give(id, weapon)` | 为机器人装备武器。如果机器人不会使用该武器，则返回 `false` |
| `bots.order(id, what)` | 设置机器人的后续行为，详见下表。调用 `bots.order(id)` 可恢复自主行动 |
| `bots.bone(id, name)` | 返回与 `place` 格式相同的骨骼位姿，找不到时返回 `nil`。将 `id` 设为 `"player"` 可以查询第三人称下的玩家骨骼 |
| `bots.bones()` | 返回所有骨骼名称，例如 `Head`、`Spine4`、`R_Hand` 和 `L_Foot` |
| `bots.doubting()` | 返回启用 `overlooked` 后仍在怀疑玩家位置的机器人数量 |

每个机器人包含下列字段。

| 名称 | 说明 |
| --- | --- |
| `.id .name .weapon` | 机器人编号、英雄名称和当前武器 |
| `.x .y .z .vx .vy .vz` | 脚部位置和各方向的速度 |
| `.head.x .head.y .head.z` | 头部位置 |
| `.health .yaw` | 生命值和水平朝向 |
| `.sees_player` | 看见玩家时为 `true` |
| `.arrived` | 到达 `go` 指定的目的地时为 `true` |

下达指令时只需填写要控制的行为，其余行为由机器人自行决定。

| 名称 | 作用 |
| --- | --- |
| `go` | 绕开墙壁走向指定位置，例如 `{x = 0, y = 0, z = 0}`。没有可行路线时，`bots.order` 返回 `false` |
| `at` | 直接将机器人置于指定位置，适合回放录制或计算出的运动轨迹。在 `on_step` 中调用 |
| `forward` `side` | 相对于当前朝向的前后和横向移动量，范围均为 -1 到 1 |
| `still` | 停在原地 |
| `look` | 将视线从玩家转向指定位置 |
| `crouch` `walk` `jump` | 蹲下、静步或跳跃，对应动作进行时为 `true` |
| `speed` | 移动速度倍率，范围 0 到 5 |
| `fire` | 设为 `false` 时从不开火，设为 `true` 时朝视线方向持续开火。省略时，发现玩家才会向其开火 |

按下按键后，让一名手持“狂徒”的机器人向你走来。

```
function on_key(name, down)
    if not down then return end
    local me = player.get()
    local x, y = util.ahead(me.yaw)
    local id = bots.spawn(me.x + x * 600, me.y + y * 600, me.z, {weapon = "Vandal", yaw = me.yaw + 180})
    if id then bots.order(id, {go = me, speed = 1.5}) end
end
```

若希望训练场中只出现自己生成的机器人，先调用 `rules.set("bots", 0)`，再调用 `bots.spawn`。

## 三维场景

场景绘制函数只能在 `on_draw` 中调用。默认情况下墙壁会遮挡后面的内容，设置 `through = true` 即可穿墙显示。

| 函数 | 作用 |
| --- | --- |
| `world.ray(x, y, z, x2, y2, z2, solid)` | 返回线段遇到的第一面墙的交点 `.x .y .z`、距离 `.distance` 和法线 `.nx .ny .nz`。未相交时返回 `nil`。将 `solid` 设为 `true` 还会检测阻挡角色的隐形墙 |
| `world.touch(x, y, z, radius, height)` | 检测角色站在该位置时与墙体重叠最深的部位，返回 `depth, nx, ny, nz`。沿法线移动相应深度即可脱离墙体。没有重叠时返回 `nil` |
| `world.object(x, y, z, x2, y2, z2)` | 返回线段遇到的第一个独立场景物体（如箱子）的 `.id`、底部坐标 `.x .y .z` 和尺寸 `.width .depth .height`。未命中时返回 `nil` |
| `world.block(how)` | 在场景中创建实体方块并返回编号。方块会保留到模组停止运行 |
| `world.block(number, how)` | 在 `on_step` 中更新 `how` 指定的属性。例如，改变位置可以模拟升降机 |
| `world.remove_block(number)` | 移除指定方块 |
| `world.explode(x, y, z, radius, damage)` | 对周围机器人造成伤害，距离越远伤害越低。返回受影响的机器人数量 |
| `world.effect(kind, x, y, z)` | 在指定位置显示 `"blood"`（血迹）或 `"sparks"`（火花）特效 |
| `world.sound("a.wav", x, y, z, volume)` | 从指定位置播放声音 |
| `world.line(x, y, z, x2, y2, z2, how)` | 绘制线段 |
| `world.ring(x, y, z, radius, how)` | 在地面绘制圆环 |
| `world.box(x, y, z, x2, y2, z2, how)` | 用两个对角点确定长方体，绘制其边框 |
| `world.text(text, x, y, z, how)` | 在指定位置绘制文字 |
| `game.on_screen(x, y, z)` | 将场景坐标投影到屏幕上，返回 `x, y`。点在视角后方时返回 `nil` |
| `game.sees(x, y, z, x2, y2, z2)` | 两点之间没有墙壁时返回 `true` |

方块的 `how` 参数可包含以下字段。

| 名称 | 说明 |
| --- | --- |
| `x` `y` `z` | 底面中心坐标 |
| `width` `depth` `height` | 宽度、深度和高度，默认均为 100 |
| `yaw` `pitch` `roll` | 水平偏转角、俯仰角和翻滚角。也可以直接传入 `place` 变换 |
| `color` `glow` | 颜色（例如 `"#FF4655"`）和发光强度（0 到 50） |
| `stops` | `"everything"` 阻挡一切，`"people"` 只阻挡角色，`"bullets"` 阻挡子弹和机器人的视线，`"nothing"` 不阻挡任何物体 |
| `hidden` | 设为 `true` 时方块仍然存在，但不显示 |

每个模组只能读取和修改自己创建的方块，上限为 512 个。移动的方块不会自动带动站在上面的角色，可用 `player.push` 推动玩家。机器人会绕开地图中的墙壁，但不会主动绕开这些方块。

下面的示例在你面前生成一堵持续 10 秒的墙。

```
function on_key(name, down)
    if not down then return end
    local me = player.get()
    local x, y = util.ahead(me.yaw)
    local wall = world.block({x = me.x + x * 300, y = me.y + y * 300, z = me.z, yaw = me.yaw, width = 20, depth = 400, height = 250, color = "#2FD6C8", glow = 0.5})
    timer.after(10, function() world.remove_block(wall) end)
end
```

## 模型、变换与载具

模型使用 Blender 等软件导出的 `.obj` 文件及配套的 `.mtl` 文件。单位为厘米，正面朝 +X，上方朝 +Z。模型受地图光照影响。材质中的 `Kd` 表示颜色，`Pr` 表示粗糙度，`Pm` 表示金属度，`Ke` 表示自发光。

变换描述物体的位置和朝向。`place.join(a, b)` 将 `a` 放入 `b` 的坐标系，例如先把车轮装到车上，再把车放进地图。

| 函数 | 作用 |
| --- | --- |
| `place.at(x, y, z, yaw, pitch, roll, size)` | 创建变换。只需指定位置，`roll` 为向右倾斜的角度 |
| `place.around(x, y, z, ax, ay, az, angle)` | 绕穿过指定点的轴旋转，适合模拟车轮或门的转动 |
| `place.join(a, b, ...)` | 依次将前一个变换放入下一个变换的坐标系 |
| `place.inverse(a)` | 返回逆变换 |
| `place.point(a, x, y, z)` | 将局部坐标转换为地图坐标，返回 `x, y, z` |
| `world.mesh("car.obj", place, how)` | 在 `on_draw` 中绘制模型 |
| `world.shadow(place, dark)` | 在地面绘制圆形阴影。应用变换的 `size` 缩放前直径为 2 厘米，`dark` 的范围为 0 到 1 |
| `game.between()` | 返回相邻两次更新之间的进度，范围为 0 到 1。绘制在 `on_step` 中移动的物体时，可用它在最近两个位置之间插值 |

模型的 `how` 参数可包含以下字段。

| 名称 | 取值 |
| --- | --- |
| `part` | 只绘制文件中指定名称的对象，省略时绘制全部对象 |
| `color` | 在原有颜色上叠加的色调 |
| `glow` | 设置自发光材质的亮度，例如 `{ lamp = 2 }` |
| `on` | `"eyes"` 以玩家双眼之间为原点，适合放置眼镜和面具。`"weapon"` 跟随手中武器，适合挂饰和自定义模型。+X 指向枪口，原点靠近扳机 |

`player.pose` 的 `how` 参数可包含以下字段。每个点都用变换内的局部坐标 `{x, y, z}` 表示。

| 名称 | 取值 |
| --- | --- |
| `seat` | 腰部位置 |
| `left_hand`, `right_hand` | 左右手的抓握位置 |
| `left_grip`, `right_grip` | 左右手所握物体的方向，从中心指向外侧 |
| `left_foot`, `right_foot` | 左右脚的落点 |
| `bend`, `side`, `look`, `nod` | 分别为背部前倾、身体右倾、头部右转和抬头的角度，单位为度 |

按下 `k` 键，脚下的滑板会朝视线方向飞行。

```
local on, now, was = false, nil, nil

function on_key(name, down)
    if name == "k" and down then
        on = not on
        local me = player.get()
        now = { x = me.x, y = me.y, z = me.z + 20 }
        was = now
        rules.set("own_movement", on)
        rules.set("third_person", on and 350 or 0)
    end
end

function on_step(dt)
    if not on then return end
    local me = player.get()
    local x, y, z = util.ahead(me.yaw, me.pitch)
    local speed = input.down("forward") and 900 or 0
    was = now
    now = { x = now.x + x * speed * dt, y = now.y + y * speed * dt, z = now.z + z * speed * dt }
    local depth, nx, ny, nz = world.touch(now.x, now.y, now.z, 42, 190)
    if depth then
        now = { x = now.x + nx * depth, y = now.y + ny * depth, z = now.z + nz * depth }
    end
    player.drive(now.x, now.y, now.z, x * speed, y * speed, z * speed, false)
end

function on_draw()
    if not on then return end
    local part = game.between()
    local x, y, z = util.lerp(was.x, now.x, part), util.lerp(was.y, now.y, part), util.lerp(was.z, now.z, part)
    world.mesh("board.obj", place.at(x, y, z, player.get().yaw))
end
```

## 批量处理方块

可以把玩家、机器人、地图物体或武器拆成许多小方块。游戏提供采样点并绘制方块，模组决定每个方块如何运动。

方块可能有几千个，每帧用 `for` 逐一处理会很慢。`list` 是一列数，一次运算就能处理整列。`x + 1`、`x * y`、`-x`、`/`、`%` 和 `^` 等运算可用于两个等长列表，也可用于列表与单个数。每次运算都会返回新列表。

| 函数 | 作用 |
| --- | --- |
| `list.new(n, value)` | 创建包含 `n` 个相同数值的列表。也可用 `list.new({1, 2, 3})` 从表创建列表。最多 65536 个元素 |
| `list.count(n)` | 依次生成 1、2、3，直到 `n` |
| `list.random(n, seed)` | 生成 0 到 1 之间的随机数。相同的种子会得到相同的序列 |
| `l[3]`, `l[3] = 5`, `#l` | 依次表示读取第 3 项、修改第 3 项和获取列表长度 |
| `l:sin()`, `l:cos()`, `l:exp()`, `l:sqrt()`, `l:abs()`, `l:floor()` | 对每项分别计算，角度以弧度为单位。`y:atan(x)` 返回每一对坐标对应的角度 |
| `l:min(a)`, `l:max(a)`, `l:clamp(a, b)` | 逐项取两者中较小的值、较大的值，或把数值限制在指定区间内 |
| `l:above(a)`, `l:below(a)` | 逐项比较，满足条件的位置为 1，其余为 0 |
| `l:pick(a, b)` | 列表中非零的位置取 `a`，为零的位置取 `b`，相当于对每项执行 `if` 判断 |
| `l:sum()`, `l:lowest()`, `l:highest()` | 分别返回列表的总和、最小值和最大值 |
| `l:order()` | 按数值从小到大返回各项的原始索引 |
| `l:from(places)` | 按给定索引取值。`l:into(places)` 执行反向操作 |

| 函数 | 作用 |
| --- | --- |
| `world.points(what, which)` | 获取表面采样点。传入 `"player"`、`"bot"` 和机器人编号、`"object"` 和物体编号，或 `"weapon"` 和武器名。返回 `nil` 表示仍在读取，下一帧可重试。返回 `false` 表示不支持 |
| `world.posed(model, air)` | 将玩家或机器人的采样点贴合到玩家当前姿势，以脚为原点返回 `x, y, z, qx, qy, qz, qw` 列表。`air` 在 0 到 1 之间控制双臂张开的程度。在 `on_draw` 中调用 |
| `world.pieces(how)` | 在 `on_draw` 中绘制方块 |
| `world.whole(model, x, y, z)` | 在指定位置绘制完整的物体或武器。每帧支持一个物体，武器使用最近读取的那一把。在 `on_draw` 中调用 |
| `world.rays(x1, y1, z1, x2, y2, z2, which)` | 批量执行 `world.ray`，返回四个列表，分别为射线前进比例（0 到 1）和命中面的法线 `nx, ny, nz`。可选参数 `which` 中值为 0 的位置会跳过检测 |

`world.points` 返回点数 `.count`、尺寸 `.width`、`.depth`、`.height`、列表 `.x .y .z .size`，以及标识颜色来源的 `.model`。建议读取一次后保留结果。每个模组最多可持有 16 份。

`world.pieces` 的 `how` 参数可包含以下字段。可按方块传入列表，也可以用一个数值统一设置。

| 名称 | 取值 |
| --- | --- |
| `x`, `y`, `z`, `size` | 每个方块的位置和边长 |
| `qx`, `qy`, `qz`, `qw` | 表示旋转的四元数 |
| `model` | 按原始顺序为每个采样点生成一个方块，并使用对应的颜色 |
| `r`, `g`, `b` | 在模型颜色上叠加的红、绿、蓝分量，范围为 0 到 1 |
| `shade` | 小于 1 变暗，大于 1 变亮 |
| `glow` | 发光强度，范围为 0 到 1 |
| `color`, `glow_color` | 用 `"#RRGGBB"` 统一设置颜色和发光颜色 |
| `glass` | 设为 `true` 时可透视。`strong` 控制可见程度，范围为 0 到 1 |
| `clear` | 距离镜头小于该值的方块不显示 |

按下 `k` 键后，玩家模型会拆成向上飘散的小方块。

```
local points, rise, since = nil, nil, 0

function on_key(name, down)
    if name ~= "k" or not down then return end
    points = not points and world.points("player") or nil
    rise, since = points and list.random(points.count) * 150, 0
    rules.set("no_body", points and true or nil)
    rules.set("third_person", points and 300 or nil)
end

function on_update(dt)
    since = since + dt
end

function on_draw()
    if not points then return end
    local me = player.get().drawn
    local x, y, z = world.posed(points.model)
    local away = (rise * since):min(400)
    world.pieces({ model = points.model, size = points.size, x = x + me.x, y = y + me.y, z = z + me.z + away, glow = away / 400 })
end
```

## 屏幕绘制

无论显示器分辨率如何，屏幕高度始终为 1080 个单位，宽度用 `draw.width()` 获取。除测量函数外，绘制函数只能在 `on_draw` 中调用。

| 函数 | 作用 |
| --- | --- |
| `draw.text(text, x, y, how)` | 绘制文字，`y` 为文字垂直中心的位置 |
| `draw.rect(x, y, w, h, how)` | 绘制矩形 |
| `draw.circle(x, y, radius, how)` | 绘制圆形 |
| `draw.arc(x, y, radius, from, to, how)` | 绘制圆弧。从正上方开始顺时针计量，单位为度 |
| `draw.line(x, y, x2, y2, how)` | 绘制线段 |
| `draw.triangle(x, y, x2, y2, x3, y3, how)` | 绘制三角形 |
| `draw.polygon({x, y, x, y, ...}, how)` | 用 3 到 200 个顶点绘制多边形 |
| `draw.image("icon.png", x, y, w, h, how)` | 绘制模组文件夹中的 PNG 或 JPG 图片 |
| `draw.width()` | 获取屏幕宽度 |
| `draw.text_width(text, how)` | 测量文字宽度 |

`how` 是可选的样式表，只需填写要更改的属性，例如 `{color = "#FF4655", alpha = 0.5}`。

| 名称 | 取值 |
| --- | --- |
| `color` | 颜色格式为 `"#RRGGBB"` 或 `"#RRGGBBAA"` |
| `color2` | 矩形底部的颜色。从顶部颜色渐变到此颜色 |
| `alpha` | 不透明度，0 为完全透明，1 为完全不透明 |
| `thick` | 线条宽度。省略时填充图形 |
| `round` | 矩形的圆角半径 |
| `angle` | 图片旋转角度，单位为度 |
| `through` | 在场景中即使被墙壁遮挡也显示 |
| `size` | 字号，默认值为 14 |
| `font` | 字体可选 `"regular"`、`"medium"`、`"bold"` 或 `"title"` |
| `align` | 对齐方式可选 `"left"`（左）、`"center"`（居中）或 `"right"`（右） |

## 窗口和按钮

调用 `input.cursor(true)` 会显示由当前模组控制的指针。在 `on_draw` 中调用控件函数，每个控件都会绘制自身并返回操作结果。

| 函数 | 作用 |
| --- | --- |
| `input.cursor(true)` | 传入 `true` 显示指针，传入 `false` 隐藏指针。不传参数时返回坐标 `x, y` |
| `ui.panel(title, x, y, w, h)` | 绘制窗口背景 |
| `ui.button(text, x, y, w, h)` | 按钮被点击的那一帧返回 `true` |
| `ui.toggle(text, x, y, w, on)` | 返回点击后的开关状态，取值为 `true` 或 `false` |
| `ui.slider(text, x, y, w, value, least, most)` | 返回调整后的滑块数值 |

下面是一个完整的窗口示例。

```
local open, power = false, 1

function on_key(key, down)
    if down then
        open = not open
        input.cursor(open)
    end
end

function on_draw()
    if not open then return end
    ui.panel("MY WINDOW", 700, 350, 520, 240)
    power = ui.slider("Power", 720, 430, 480, power, 0, 10)
    if ui.button("USE IT", 720, 500, 160) then
        rules.set("damage", power)
    end
end
```

## 按键与声音

| 函数 | 作用 |
| --- | --- |
| `input.down(name)` | 检查按键是否按住。可以传入模组定义的按键名，也可使用游戏动作名 `forward back left right jump crouch walk fire aim reload use inspect primary secondary melee last_weapon next_weapon previous_weapon ability1 ability2 signature ultimate` |
| `input.press(name)` | 在当前帧模拟一次按键。要持续按住，请每帧调用 |
| `input.stop(name)` | 在当前帧阻止游戏响应此按键。`input.down` 仍可读取其状态 |
| `input.key("F5")` | 检查键盘上的指定按键是否按住 |
| `input.name(name)` | 获取模组按键或游戏动作绑定的键名，例如 `V` |
| `input.grab(true)` | 让模组接管鼠标和武器，直到调用 `input.grab(false)` |
| `input.mouse()` | 返回本帧鼠标的移动量 `x, y` 和滚轮方向（1、0 或 -1） |
| `sound.play("hit.wav", volume)` | 播放模组文件夹中的 16 位 WAV 文件，音量范围为 0 到 2 |
| `sound.menu(name)` | 播放菜单音效，可选 `hover`、`click`、`open`、`close` 或 `equip` |
| `sound.loop("engine.wav", volume, pitch)` | 循环播放音效，直到手动停止。返回音效编号，音高倍率范围为 0.5 到 2 |
| `sound.set(number, volume, pitch)` | 在播放期间调整音量和音高。打开菜单时音效会静音，再次调用此函数可恢复 |
| `sound.stop(number)` | 停止指定的循环音效 |
| `music.play("song.mp3")` | 播放模组文件夹中的 MP3、M4A、FLAC 或 WAV 文件，一次播放一首 |
| `music.set(volume, paused)` | 设置音量（0 到 1）和暂停状态 |
| `music.get()` | 返回 `.playing`、`.ended`、`.time`、`.duration`、`.error` 和 `.beat`。其中 `.beat` 表示当前低频强度，范围为 0 到 1 |
| `music.stop()` | 停止播放音乐 |

## 游戏、计时与存储

| 函数 | 作用 |
| --- | --- |
| `game.say(text)` | 向聊天窗口写入文字 |
| `game.command(name, about, f)` | 在游戏内注册聊天命令 `/name`，执行时调用 `f(args)`。玩家可用 `/help` 查看命令。只传名称调用 `game.command(name)` 即可移除命令 |
| `game.score()` | 返回击杀数 `.kills`、阵亡数 `.deaths`、射击次数 `.shots`、命中数 `.hits`、爆头数 `.headshots`、命中率 `.accuracy`（0 到 100）和用时 `.seconds` |
| `game.map()` | 返回地图名称 |
| `game.time()` | 返回进入场景后经过的实际秒数 |
| `game.date()` | 返回日期和时间字段 `.year .month .day .weekday .hour .minute .second` |
| `game.fps()` | 返回每秒帧数 |
| `game.restart()` | 重新开始对局 |
| `game.send(name, value)` | 在所有已启用的模组中触发 `on_message` |
| `timer.after(seconds, f)` | 等待指定秒数后调用一次 `f` |
| `timer.every(seconds, f)` | 每隔指定秒数调用一次 `f` |
| `timer.cancel(id)` | 使用 `after` 或 `every` 返回的 `id` 取消计时器 |
| `save.set(name, value)` | 保存数字、文字、表或布尔值（`true` 或 `false`），关闭游戏后仍会保留 |
| `save.get(name, missing)` | 读取保存的值，找不到时返回 `missing` |
| `include("other.lua")` | 运行同一模组文件夹中的另一个脚本并取得其返回值 |
| `print(...)` | 将内容写入模组详情页的控制台 |

## 工具函数

以下函数可处理模组中的常见任务。也可以使用 Lua 的 `math`、`string` 和 `table` 库。

| 函数 | 作用 |
| --- | --- |
| `util.clamp(v, least, most)` | 把数值限制在指定范围内 |
| `util.lerp(a, b, part)` | 在 `a` 和 `b` 之间进行线性插值，0 对应 `a`，1 对应 `b` |
| `util.approach(now, target, rate, dt)` | 平滑地接近目标值，效果与帧率无关 |
| `util.round(v, places)` | 四舍五入到指定小数位。例如 `util.round(2.345, 2)` 返回 2.35 |
| `util.distance(a, b)` | 计算两个具有 `.x .y .z` 字段的点之间的距离 |
| `util.ahead(yaw, pitch)` | 返回朝向指定角度的单位向量 `x, y, z`，乘以距离即可得到位移 |
| `util.angles(from, to)` | 返回从一点望向另一点所需的 `yaw, pitch` |
| `util.turn(from, to)` | 返回从一个角度转到另一个角度的最短转角 |
| `util.pick(list)` | 从列表中随机选取一项 |
| `util.mix(color, color2, part)` | 在两种颜色之间插值 |
| `util.rainbow(part)` | 返回彩虹上的一种颜色，参数从 0 到 1 对应完整一圈 |
| `util.time(seconds)` | 将秒数转换为时间文本，例如 75 秒显示为 `1:15` |
| `util.encode(table)` | 将表编码为 JSON 文本 |
| `util.decode(text)` | 将 JSON 文本解码为表 |
| `util.read("data.txt")` | 读取模组目录中的文件内容，失败时返回 `nil` |
| `util.files("songs")` | 列出模组内指定文件夹中的文件 |

## 实用示例

以下代码片段可以复制、组合和修改。想从完整模组开始，可以使用“创建”页的模板。

| 目标 | 参考 |
| --- | --- |
| 调整速度、跳跃、重力、后坐力或机器人数量 | `rules.set` |
| 调整单把武器的伤害、弹匣容量或射速 | `weapon.set` |
| 控制子弹方向或额外发射子弹 | `on_fire` 和 `weapon.shoot` |
| 决定哪些攻击能伤害机器人 | `on_damage` |
| 躲避、拦截或反弹机器人的射击 | `on_shot_at` |
| 每次击杀后获得奖励 | `on_kill` |
| 自定义训练或游戏模式 | `bots.spawn`、`bots.order` 和 `world.block` |
| 传送、冲刺或飞行 | `player.teleport`、`player.push` 和 `player.drive` |
| 在屏幕上绘制内容 | `on_draw` 和 `draw.text` |
| 为武器添加挂饰或更换模型 | `world.mesh`，设置 `on = "weapon"` |
| 添加自定义音效和音乐 | `sound.play` 和 `music.play` |
| 用一个按键触发多个动作 | `on_key` 和 `input.press` |

让每一枪都射向准星所指机器人的脚下。

```
function on_fire(shot)
    local id = player.aims_at()
    local foot = id and bots.bone(id, "R_Foot")
    if not foot then return end
    local x, y, z = place.point(foot, 0, 0, 0)
    for _, b in ipairs(shot.bullets) do
        b.dx, b.dy, b.dz = x - b.x, y - b.y, z - b.z
    end
end
```

让子弹碰到墙壁后反弹一次。

```
function on_shot(shot)
    if shot.extra or not shot.nx then return end
    local k = 2 * (shot.dx * shot.nx + shot.dy * shot.ny + shot.dz * shot.nz)
    local x, y, z = shot.dx - k * shot.nx, shot.dy - k * shot.ny, shot.dz - k * shot.nz
    weapon.shoot(shot.x + shot.nx, shot.y + shot.ny, shot.z + shot.nz, x, y, z)
end
```

在模组文件夹中放入 `charm.obj`，将挂饰挂在武器上。

```
function on_draw()
    local swing = math.sin(game.time() * 4) * 8
    world.mesh("charm.obj", place.at(10, 4, 2, 0, swing, 0), {on = "weapon"})
end
```

让机器人射出的子弹飞回自己身上。

```
function on_shot_at(shot)
    if shot.landed then
        bots.hurt(shot.bot, shot.damage)
        return false
    end
end
```

每次击杀后恢复生命值，并切换到列表中的下一把武器。

```
local all, now = {"Classic", "Sheriff", "Spectre", "Vandal", "Operator"}, 1

function on_kill()
    player.set_health(150)
    now = now % #all + 1
    weapon.give(all[now])
end
```

创建一个生命值很高的首领机器人，并在它头顶显示血条。

```
local boss, most = nil, 2000

function on_start() rules.set("bots", 1) end

function on_bot_spawn(id)
    boss = id
    bots.set_health(id, most)
end

function on_draw()
    for _, bot in ipairs(bots.list()) do
        if bot.id == boss then
            draw.rect(draw.width() / 2 - 300, 130, 600, 14, {color = "#161C23", alpha = 0.8, round = 6})
            draw.rect(draw.width() / 2 - 300, 130, 600 * bot.health / most, 14, {color = "#FF4655", round = 6})
        end
    end
end
```

每次击杀后随机切换武器。

```
function on_kill()
    weapon.give(util.pick(weapon.list()))
end
```

让射击产生击退和击飞效果。

```
function on_hit(hit)
    local me = player.get()
    local x, y = util.ahead(me.yaw)
    bots.push(hit.bot, x * 900, y * 900, 350)
end
```

让机器人分波出现，难度逐波提高。

```
local wave, kills = 1, 0

local function begin()
    rules.set("bots", math.min(12, 2 + wave))
    rules.set("bot_reaction", math.max(0.2, 1.3 - wave * 0.1))
    game.say("Wave " .. wave)
end

on_start = begin

function on_kill()
    kills = kills + 1
    if kills >= wave * 5 then
        wave, kills = wave + 1, 0
        begin()
    end
end
```

每次击杀后提升移动速度，再让加速效果逐渐消退。

```
local rush = 0

function on_kill() rush = math.min(1, rush + 0.35) end

function on_update(dt)
    rush = math.max(0, rush - dt * 0.15)
    rules.set("speed", 1 + rush)
    rules.set("fov", 1 + rush * 0.12)
end
```

让两个模组互相发送消息。

```
-- in one:
function on_kill() game.send("points", 100) end

-- in the other:
local all = 0
function on_message(name, value)
    if name == "points" then all = all + value end
end
```

添加一条切换低重力的聊天命令。玩家可以在 `/help` 中查看它。

```
local low = false

function on_start()
    game.command("moon", "Toggle low gravity", function(args)
        if args == "on" then low = true
        elseif args == "off" then low = false
        else low = not low end
        rules.set("gravity", low and 0.35 or nil)
        game.say("Moon gravity: " .. (low and "ON" or "OFF"))
    end)
end
```

## 模组的运行限制

模组可能由其他人编写，因此每个模组都在独立的环境中运行。

- 模组只能读取自己文件夹中的文件，不能写入文件、运行外部程序或访问网络。
- 每次调用限时 0.25 秒，每个模组的内存上限为 64 MB。超出限制或发生错误时，只有该模组停止运行，游戏会继续。
- `setmetatable` 不接受带有 `__gc` 的表，因为其中的代码会超出调用的时间限制。
- 模组停止运行时，移动速度、重力和鼠标控制会恢复正常。
- 模组仅影响 ValEngine，不会改动《无畏契约》。

有缺陷的模组仍可能让游戏卡住。遇到这种情况，请关闭游戏，再把对应的文件夹移出 `mods` 目录。
