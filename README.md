# <a id="Top">Tuya circuit breaker 63A Zigbee with custom firmware</a>

[![](https://img.shields.io/badge/Repository-tuya__circuit__breaker__63a__zrd-blue.svg?logo=github)](https://github.com/slacky1965/tuya_circuit_breaker_63a_zrd)
[![](https://img.shields.io/github/v/release/slacky1965/tuya_circuit_breaker_63a_zrd.svg)](https://github.com/slacky1965/tuya_circuit_breaker_63a_zrd/releases)

<img src="doc/images/tuya_circuit_breaker_63a.jpg"/>

### Custom firmware for Tuya models

- TS0601
	_TZE28C1000000_geabeatp

<img src="doc/images/tuya_circuit_breaker_63a_pcb1.jpg"/>

<img src="doc/images/tuya_circuit_breaker_63a_pcb2.jpg"/>

**Автор не несет никакой ответственности, если вы, воспользовавшись этим проектом, превратите свой умный выключатель в полоумный.**

Если у вас другая сигнатура или плата, лучше не заливать.

Проверялся в zigbee2mqtt.

> [!NOTE]
> Меняется прошивка только модуля **ZTU**, т.е. **Zigbee** часть. Логика устройства остается **оригинальная**.

---

## Как обновить. 

#### Шаг 1. Добавление оригинального выключателя в z2m

У вас должно получиться что-то типа вот такого

<div align="center">
<img src="doc/images/z2m_about_orig.jpg" alt="Оригинальный выключатель в z2m"/>
<p align="center"><em>Оригинальный выключатель в z2m</em></p>
</div>

#### Шаг 2. Загрузка OTA-образа и запуск обновления

Далее жмем на синее облачко и выбираем **custom firmware** и добавляем **ОТА** образ для обновления - [1141-d3a3-1111114b-tuya_circuit_breaker_63a_zrd.zigbee](https://github.com/slacky1965/tuya_circuit_breaker_63a_zrd/raw/refs/heads/main/bin/1141-d3a3-1111114b-tuya_circuit_breaker_63a_zrd.zigbee) и жмем обновить.

<div align="center">
<img src="doc/images/z2m_ota_update.jpg" alt="Добавление OTA-образа в z2m"/>
<p align="center"><em>Добавление OTA-образа в z2m</em></p>
</div>

#### Шаг 3. Проверка лога и результата

В разделе ОТА можно наблюдать шкалу загрузки обновления.

<div align="center">
<img src="doc/images/z2m_ota_update2.jpg" alt="OTA: шкала обновления"/>
<p align="center"><em>OTA: шкала обновления</em></p>
</div>

В логе можно наблюдать отчеты об обновлении.

<div align="center">
<img src="doc/images/z2m_ota_update_log1.jpg" alt="Лог: обновление началось"/>
<p align="center"><em>Лог: обновление началось</em></p>
</div>

В процессе обновления в логе также можно увидеть информацию о кол-ве оставшихся секунд и процент загрузки.

<div align="center">
<img src="doc/images/z2m_ota_update_log2.jpg" alt="Лог: оставшееся время и процент загрузки"/>
<p align="center"><em>Лог: оставшееся время и процент загрузки</em></p>
</div>

Также в логе можно наблюдать окончание обновления.

<div align="center">
<img src="doc/images/z2m_ota_update_log3.jpg" alt="Лог: обновление завершено"/>
<p align="center"><em>Лог: обновление завершено</em></p>
</div>

После успешного обновления нужно разрешить добавление новых устройств в z2m и выключатель сам подключится к сети уже с новым именем и адресом. Старую версию выключателя принудительно удаляем. У вас должно получиться что-то в этом роде.

<div align="center">
<img src="doc/images/z2m_about.jpg" alt="Выключатель после обновления в z2m (about)"/>
<p align="center"><em>Выключатель после обновления в z2m (about)</em></p>
</div>

<div align="center">
<img src="doc/images/z2m_exposes.jpg" alt="Выключатель после обновления в z2m (exposes)"/>
<p align="center"><em>Выключатель после обновления в z2m (exposes)</em></p>
</div>

---

Связаться со мной можно в **[Telegram](https://t.me/slacky1965)**.

### Если захотите отблагодарить автора, то это можно сделать через [ЮMoney](https://yoomoney.ru/to/4100118300223495)

P.S. Выключатель покупался на [Али](https://ali.click/83xsv1k).

## История версий
- 1.0.01
	- Начало.
	
[Наверх](#Top)

