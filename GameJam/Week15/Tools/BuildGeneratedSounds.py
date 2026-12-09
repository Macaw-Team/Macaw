"""
Week15 게임플레이 효과음 생성기 (sfxr 방식의 간단한 합성).

사각파·톱니파·삼각파·사인파·노이즈 오실레이터와 음높이 미끄러짐, 비브라토,
아르페지오(음 이어 붙이기), 엔벨로프, 간단한 로우패스로 짧은 효과음을 만듭니다.
군중 발소리 반복음만 SourceArt/Audio/Footsteps 의 실제 발소리 녹음을 섞어 만듭니다.
씨앗(seed)을 고정해 매번 같은 소리가 나옵니다. 소리를 바꾸고 싶으면 아래 SOUNDS 의 값을 고치고 다시 실행합니다.

Content/Audio/Week15/Generated/ 아래에 44.1kHz 16bit 모노 .wav 를 만듭니다.

사용: python Tools/BuildGeneratedSounds.py
"""

import math
import random
import struct
import wave
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
OUT_DIR = ROOT / "Content" / "Audio" / "Week15" / "Generated"
RATE = 44100
# 정규화할 최대 진폭(0~1). 1 이면 찢어지기 쉬워 약간 낮춤
PEAK = 0.7


def note(semitone):
    """A4(440Hz) 기준 반음 수의 주파수"""
    return 440.0 * (2.0 ** (semitone / 12.0))


def oscillator(wave_type, phase, duty, rng):
    """phase 는 0~1. 한 주기 안의 위치"""
    if wave_type == "square":
        return 1.0 if phase < duty else -1.0
    if wave_type == "saw":
        return 2.0 * phase - 1.0
    if wave_type == "triangle":
        return 4.0 * phase - 1.0 if phase < 0.5 else 3.0 - 4.0 * phase
    if wave_type == "sine":
        return math.sin(2.0 * math.pi * phase)
    if wave_type == "noise":
        return rng.uniform(-1.0, 1.0)
    raise ValueError(wave_type)


def synth(
    wave_type="square",
    freq=440.0,
    slide=0.0,  # 초당 주파수 배율 변화(옥타브/초). 양수면 올라감
    duration=0.2,
    attack=0.005,
    punch=0.0,  # 시작 직후 잠깐 커지는 정도(0~1)
    decay_power=1.0,  # 1 이면 직선 감쇠, 크면 빨리 줄어듦
    duty=0.5,
    vibrato_depth=0.0,  # 반음 단위
    vibrato_rate=6.0,
    arpeggio=None,  # [(시작 시간 비율 0~1, 반음 이동)] 순서대로 음높이를 바꿈
    lowpass=1.0,  # 1 이면 필터 없음. 작을수록 둔해짐
    noise_hold=1,  # 노이즈 값을 몇 샘플 유지할지(클수록 낮은 노이즈)
    seed=1,
):
    rng = random.Random(seed)
    total = int(duration * RATE)
    samples = []
    phase = 0.0
    filtered = 0.0
    noise_value = 0.0
    for i in range(total):
        t = i / RATE
        progress = i / max(1, total - 1)

        semis = 0.0
        if arpeggio:
            for start, shift in arpeggio:
                if progress >= start:
                    semis = shift
        semis += vibrato_depth * math.sin(2.0 * math.pi * vibrato_rate * t)
        f = freq * (2.0 ** (slide * t)) * (2.0 ** (semis / 12.0))
        f = max(20.0, min(f, RATE * 0.45))

        phase += f / RATE
        phase -= math.floor(phase)

        if wave_type == "noise":
            if i % noise_hold == 0:
                noise_value = rng.uniform(-1.0, 1.0)
            value = noise_value
        else:
            value = oscillator(wave_type, phase, duty, rng)

        filtered += (value - filtered) * lowpass
        value = filtered

        if t < attack:
            env = t / attack
        else:
            remain = 1.0 - (t - attack) / max(1e-6, duration - attack)
            env = max(0.0, remain) ** decay_power
            env *= 1.0 + punch * max(0.0, 1.0 - (t - attack) / 0.05)
        samples.append(value * env)
    return samples


def mix(*layers):
    """(시작 초, 볼륨, 샘플) 들을 겹침"""
    length = max(int(start * RATE) + len(data) for start, _, data in layers)
    out = [0.0] * length
    for start, volume, data in layers:
        offset = int(start * RATE)
        for i, v in enumerate(data):
            out[offset + i] += v * volume
    return out


def finish(samples, loop=False):
    """끝을 짧게 흐리고(반복음은 이음매가 끊기지 않게 흐리지 않음) 최대 진폭을 PEAK 로 맞춤"""
    fade = 0 if loop else min(len(samples), int(0.005 * RATE))
    for i in range(fade):
        samples[-1 - i] *= i / fade
    peak = max(abs(v) for v in samples) or 1.0
    return [v / peak * PEAK for v in samples]


def write_wav(name, samples):
    path = OUT_DIR / f"{name}.wav"
    data = b"".join(struct.pack("<h", int(max(-1.0, min(1.0, v)) * 32767)) for v in finish(samples, name.endswith("_loop")))
    with wave.open(str(path), "wb") as f:
        f.setnchannels(1)
        f.setsampwidth(2)
        f.setframerate(RATE)
        f.writeframes(data)
    return path


def sizzle_loop(duration=3.0, seed=11):
    """용암에 빠질 때 끊기지 않고 이어지는 '치이이이익' 반복음.
    고역 노이즈를 고르게 깔고, 크기는 천천히만 출렁이며, 자글거림은 작게 섞어 '칙칙' 끊겨 들리지 않게 함.
    끝에 더 만든 꼬리를 처음 부분에 교차해 섞어 이음매가 들리지 않게 함"""
    rng = random.Random(seed)
    total = int(duration * RATE)
    overlap = int(0.15 * RATE)
    raw = []
    low = 0.0
    smooth = 0.0
    crackle = 0.0
    for i in range(total + overlap):
        t = i / RATE
        white = rng.uniform(-1.0, 1.0)
        # 낮은 성분을 빼 '쉬~' 하는 고역만 남기고, 너무 날카로운 끝은 살짝 깎음
        low += (white - low) * 0.06
        smooth += ((white - low) - smooth) * 0.55
        # 아주 작은 자글거림. 자주 생기고 빨리 사라져 끊김 없이 섞임
        if rng.random() < 0.01:
            crackle = rng.uniform(0.1, 0.3)
        crackle *= 0.97
        # 반복 길이에 맞춘 느린 출렁임(정수 번 돌아 이음매에서도 이어짐)
        wobble = 0.85 + 0.15 * math.sin(2.0 * math.pi * 2.0 * t / duration)
        raw.append((smooth + rng.uniform(-1.0, 1.0) * crackle) * wobble)
    out = raw[:total]
    for k in range(overlap):
        mix_in = k / overlap
        out[k] = out[k] * mix_in + raw[total + k] * (1.0 - mix_in)
    return out

def fireworks(seed=21):
    """화려한 불꽃놀이: 피융 하고 솟아오르는 소리, 크게 터지는 '펑', 이어지는 작은 터짐 두 번,
    오래 반짝이며 흩어지는 불꽃 소리를 겹치고 짧은 메아리를 더함"""
    rng = random.Random(seed)
    duration = 2.4
    total = int(duration * RATE)
    out = [0.0] * total

    def add(start, data, volume):
        offset = int(start * RATE)
        for k, v in enumerate(data):
            if offset + k < total:
                out[offset + k] += v * volume

    # 솟아오르는 '피융': 높아지는 휘파람에 바람 소리를 살짝 섞음
    launch = []
    phase = 0.0
    for k in range(int(0.45 * RATE)):
        t = k / RATE
        phase += (700.0 + 2600.0 * (t / 0.45) ** 1.5) / RATE
        env = min(1.0, t / 0.3) * (1.0 - max(0.0, t - 0.4) / 0.05)
        launch.append((math.sin(2.0 * math.pi * phase) * 0.6 + rng.uniform(-1.0, 1.0) * 0.25) * env)
    add(0.0, launch, 0.35)

    def burst(size):
        """터지는 순간: 둔한 노이즈 덩어리와 낮게 울리는 '쿵'"""
        data = []
        smooth = 0.0
        for k in range(int(0.7 * RATE)):
            t = k / RATE
            smooth += (rng.uniform(-1.0, 1.0) - smooth) * 0.25
            data.append(smooth * math.exp(-t * 9.0 / size) + 0.8 * math.sin(2.0 * math.pi * 70.0 * t) * math.exp(-t * 7.0 / size))
        return data

    def sparkles(start, length, count, volume):
        """흩어지며 반짝이는 불꽃: 아주 짧고 밝은 '틱' 여러 개. 뒤로 갈수록 작아짐"""
        for _ in range(count):
            at = rng.uniform(0.0, length)
            amp = volume * rng.uniform(0.3, 1.0) * (1.0 - at / length) ** 0.7
            tick_length = int(rng.uniform(0.002, 0.006) * RATE)
            add(start + at, [rng.uniform(-1.0, 1.0) * (1.0 - k / tick_length) for k in range(tick_length)], amp)

    add(0.45, burst(1.0), 1.0)
    sparkles(0.5, 1.8, 260, 0.35)
    add(0.85, burst(0.5), 0.45)
    sparkles(0.9, 1.2, 90, 0.2)
    add(1.1, burst(0.4), 0.35)
    sparkles(1.15, 1.1, 70, 0.18)

    # 하늘에서 울리는 듯한 짧은 메아리
    dry = list(out)
    for delay, gain in ((0.12, 0.3), (0.26, 0.15)):
        offset = int(delay * RATE)
        for k in range(total - offset):
            out[k + offset] += dry[k] * gain
    return out


def grand_fireworks(seed=37):
    """스테이지 클리어용 큰 불꽃놀이: 높이가 다른 피융 세 발이 연달아 솟아 크게 터지고,
    마지막에 여러 발이 한꺼번에 터지는 피날레와 길게 타닥거리는 불꽃, 넓은 메아리를 더함"""
    rng = random.Random(seed)
    duration = 4.8
    total = int(duration * RATE)
    out = [0.0] * total

    def add(start, data, volume):
        offset = int(start * RATE)
        for k, v in enumerate(data):
            if 0 <= offset + k < total:
                out[offset + k] += v * volume

    def launch(low, high, length):
        """솟아오르는 '피융': low Hz 에서 high Hz 로 높아지는 휘파람에 바람 소리를 살짝 섞음"""
        data = []
        phase = 0.0
        for k in range(int(length * RATE)):
            t = k / RATE
            phase += (low + (high - low) * (t / length) ** 1.5) / RATE
            env = min(1.0, t / (length * 0.6)) * (1.0 - max(0.0, t - length + 0.05) / 0.05)
            data.append((math.sin(2.0 * math.pi * phase) * 0.6 + rng.uniform(-1.0, 1.0) * 0.25) * env)
        return data

    def burst(size, thump_hz=70.0):
        """터지는 순간: 둔한 노이즈 덩어리와 낮게 울리는 '쿵'"""
        data = []
        smooth = 0.0
        for k in range(int(0.9 * RATE)):
            t = k / RATE
            smooth += (rng.uniform(-1.0, 1.0) - smooth) * 0.25
            data.append(smooth * math.exp(-t * 9.0 / size) + 0.8 * math.sin(2.0 * math.pi * thump_hz * t) * math.exp(-t * 7.0 / size))
        return data

    def sparkles(start, length, count, volume):
        """흩어지며 반짝이는 불꽃: 아주 짧고 밝은 '틱' 여러 개. 뒤로 갈수록 작아짐"""
        for _ in range(count):
            at = rng.uniform(0.0, length)
            amp = volume * rng.uniform(0.3, 1.0) * (1.0 - at / length) ** 0.7
            tick_length = int(rng.uniform(0.002, 0.006) * RATE)
            add(start + at, [rng.uniform(-1.0, 1.0) * (1.0 - k / tick_length) for k in range(tick_length)], amp)

    def crackle(start, length, count, volume):
        """타닥거리는 불꽃: 짧은 '탁' 소리가 무리 지어 터짐"""
        for _ in range(count):
            at = rng.uniform(0.0, length)
            amp = volume * rng.uniform(0.5, 1.0) * (1.0 - at / length) ** 0.5
            pop_length = int(0.012 * RATE)
            add(start + at, [rng.uniform(-1.0, 1.0) * math.exp(-k / (pop_length * 0.25)) for k in range(pop_length)], amp)

    # 세 발이 연달아 솟아 터짐
    for start, low, high, size, thump in ((0.0, 650.0, 2400.0, 1.0, 70.0), (0.35, 800.0, 3000.0, 0.9, 85.0), (0.7, 700.0, 2700.0, 1.1, 60.0)):
        add(start, launch(low, high, 0.45), 0.3)
        add(start + 0.45, burst(size, thump), 0.8)
        sparkles(start + 0.5, 1.6, 180, 0.3)

    # 피날레: 여러 발이 한꺼번에 솟아 연달아 크게 터짐
    add(1.5, launch(600.0, 3200.0, 0.5), 0.25)
    add(1.55, launch(900.0, 3600.0, 0.45), 0.2)
    for at, size, volume in ((2.0, 1.4, 1.0), (2.12, 0.8, 0.6), (2.25, 1.0, 0.7), (2.45, 0.6, 0.5), (2.6, 1.2, 0.6)):
        add(at, burst(size, rng.uniform(55.0, 80.0)), volume)
    sparkles(2.05, 2.6, 520, 0.35)
    crackle(2.3, 2.3, 160, 0.4)

    # 하늘에서 넓게 울리는 메아리
    dry = list(out)
    for delay, gain in ((0.13, 0.3), (0.29, 0.18), (0.5, 0.1)):
        offset = int(delay * RATE)
        for k in range(total - offset):
            out[k + offset] += dry[k] * gain
    return out


# 군중 발소리에 쓰는 실제 발소리 녹음. 0.3초 칸마다 하나씩 이어 붙인 모노 wav (출처는 같은 폴더의 license.txt)
FOOTSTEP_SHEET = ROOT / "SourceArt" / "Audio" / "Footsteps" / "footsteps_sheet.wav"
FOOTSTEP_SLOT = 0.3
# 시트의 칸 순서: 천 스치는 소리 4개, 가죽 신발 발소리 4개
FOOTSTEP_KINDS = ["cloth"] * 4 + ["leather"] * 4


def load_footsteps():
    """시트를 칸별로 잘라 앞뒤 무음을 빼고 최대 진폭을 1로 맞춘 발소리 목록 [(종류, 샘플)]"""
    with wave.open(str(FOOTSTEP_SHEET), "rb") as f:
        assert f.getnchannels() == 1 and f.getsampwidth() == 2 and f.getframerate() == RATE
        raw = f.readframes(f.getnframes())
    data = [v / 32768.0 for v in struct.unpack(f"<{len(raw) // 2}h", raw)]
    slot = int(FOOTSTEP_SLOT * RATE)
    steps = []
    for index, kind in enumerate(FOOTSTEP_KINDS):
        sample = data[index * slot:(index + 1) * slot]
        peak = max(abs(v) for v in sample) or 1.0
        last = max(k for k, v in enumerate(sample) if abs(v) > peak * 0.01)
        steps.append((kind, [v / peak for v in sample[:last + 1]]))
    return steps


def crowd_walk_loop(duration=4.0, steps_per_second=70.0, seed=31):
    """여러 사람이 걷는 발소리 반복음. 실제 발소리 녹음을 빠르기(음높이)·크기·시점을 바꿔 가며 겹침.
    끝과 처음이 이어지도록 넘친 꼬리를 앞쪽으로 감아 넣음"""
    rng = random.Random(seed)
    steps = load_footsteps()
    leather = [sample for kind, sample in steps if kind == "leather"]
    cloth = [sample for kind, sample in steps if kind == "cloth"]
    total = int(duration * RATE)
    out = [0.0] * total
    for _ in range(int(duration * steps_per_second)):
        # 신발 소리가 주이고 옷 스치는 소리는 조금 작게 섞음
        is_leather = rng.random() < 0.7
        sample = rng.choice(leather if is_leather else cloth)
        # 원래보다 느리게(1 미만) 재생해 음을 낮추고 묵직하게 함
        rate = rng.uniform(0.15, 0.3)
        gain = (1.0 if is_leather else 0.6) * (0.25 + 0.75 * rng.random() ** 1.5)
        start = rng.randrange(total)
        # 빠르기를 바꿔 다시 뽑음(선형 보간). 빠를수록 음이 높고 짧아짐
        length = int(len(sample) / rate)
        for k in range(length):
            position = k * rate
            base = int(position)
            frac = position - base
            nxt = sample[base + 1] if base + 1 < len(sample) else 0.0
            out[(start + k) % total] += (sample[base] * (1.0 - frac) + nxt * frac) * gain
    return out


# 이름: (용도, 만드는 함수)
SOUNDS = {
    # 명령 해제: 내려가는 블립
    "command_remove": ("명령 해제", lambda: synth("square", note(10), slide=-3.0, duration=0.1, duty=0.25, lowpass=0.4)),
    # 미리보기 방향 바꾸기: 아주 짧은 틱
    "command_rotate": ("미리보기 방향 변경", lambda: synth("triangle", note(15), duration=0.035, decay_power=2.0)),
    # Q/E 명령 종류 바꾸기: 두 음
    "command_cycle": ("명령 종류 전환(Q/E)", lambda: synth("square", note(7), duration=0.08, duty=0.3, arpeggio=[(0.0, 0), (0.5, 5)], lowpass=0.5)),
    # 구출(스테이지 첫 출구 도착): 화려한 불꽃놀이
    "crowd_rescue": ("군중 첫 구출(출구 도착)", lambda: fireworks()),
    "stage_clear_fireworks": ("스테이지 클리어(더 큰 불꽃놀이)", lambda: grand_fireworks()),
    # 추락·용암에 빠짐: 이어지는 치이이익(반복). 빠지는 사람이 있는 동안 크게, 없으면 잦아들게 볼륨을 바꿈
    "crowd_sizzle_loop": ("군중 추락·용암에 빠짐(반복)", lambda: sizzle_loop()),
    # 군중 이동: 멈출 때까지 반복 재생하며 가까운 인원에 따라 볼륨을 바꿈
    "crowd_walk_loop": ("군중 이동(반복)", lambda: crowd_walk_loop()),
    # 루트 아이템 줍기: 올라가는 아르페지오
    "pickup_collect": ("명령 루트 아이템 줍기", lambda: synth("square", note(0), duration=0.35, duty=0.5, arpeggio=[(0.0, 0), (0.2, 4), (0.4, 7), (0.6, 12)], lowpass=0.5)),
    # 바닥 스위치 눌림: 낮은 쿵 + 딸깍
    "switch_press": ("바닥 스위치 눌림", lambda: mix(
        (0.0, 1.0, synth("sine", note(-30), slide=-1.5, duration=0.25, decay_power=2.0, punch=0.5)),
        (0.0, 0.5, synth("noise", duration=0.04, decay_power=2.0, lowpass=0.6, seed=3)),
        (0.08, 0.4, synth("square", note(-2), duration=0.05, duty=0.25, lowpass=0.5)),
    )),
    # VIP 합류: 밝은 세 음
    "vip_join": ("VIP 합류", lambda: synth("triangle", note(4), duration=0.32, arpeggio=[(0.0, 0), (0.33, 3), (0.66, 8)], punch=0.3)),
    # VIP 구출: 크게 올라가는 네 음 + 화음
    "vip_rescue": ("VIP 구출", lambda: mix(
        (0.0, 0.7, synth("square", note(3), duration=0.55, duty=0.5, arpeggio=[(0.0, 0), (0.18, 4), (0.36, 7), (0.54, 12)], lowpass=0.45)),
        (0.0, 0.5, synth("triangle", note(-9), duration=0.55, arpeggio=[(0.0, 0), (0.54, 7)])),
    )),
    # VIP 추락: 슬프게 내려가는 세 음
    "vip_fall": ("VIP 추락", lambda: synth("square", note(0), duration=0.6, duty=0.5, arpeggio=[(0.0, 0), (0.33, -2), (0.66, -6)], vibrato_depth=0.25, vibrato_rate=6, lowpass=0.3, decay_power=0.6)),
    # 플레이어 부활: 반짝이며 올라감
    "player_respawn": ("플레이어 부활", lambda: mix(
        (0.0, 0.6, synth("sine", note(0), slide=2.0, duration=0.4, vibrato_depth=1.0, vibrato_rate=20)),
        (0.0, 0.3, synth("triangle", note(12), slide=2.0, duration=0.4)),
    )),
    # 탈출 알림: 맑은 종소리 한 음. 탈출 인원이 늘수록 게임이 음높이를 올려 재생한다(기본 C4, 최대 두 옥타브 위)
    "crowd_escape_ping": ("탈출 알림(음높이는 게임에서 올림)", lambda: mix(
        (0.0, 0.7, synth("sine", note(-9), duration=0.45, attack=0.003, decay_power=3.0)),
        (0.0, 0.25, synth("sine", note(3), duration=0.3, attack=0.003, decay_power=4.0)),
        (0.0, 0.12, synth("sine", note(10), duration=0.18, attack=0.002, decay_power=5.0)),
    )),
    # 플레이어 점프: 짧고 가볍게 튀어 오르는 소리. 공중 점프는 같은 소리를 높여 낸다
    "player_jump": ("플레이어 점프", lambda: mix(
        (0.0, 0.7, synth("sine", note(-5), slide=2.5, duration=0.14, punch=0.3, decay_power=1.5)),
        (0.0, 0.25, synth("triangle", note(7), slide=2.5, duration=0.1, decay_power=2.0)),
    )),
}


def main():
    OUT_DIR.mkdir(parents=True, exist_ok=True)
    # 목록에서 빠진 소리 파일은 지움
    for old in OUT_DIR.glob("*.wav"):
        if old.stem not in SOUNDS:
            old.unlink()
            print(f"삭제 {old.relative_to(ROOT)}")
    for name, (usage, build) in SOUNDS.items():
        path = write_wav(name, build())
        print(f"{path.relative_to(ROOT)}  {usage}")
    (OUT_DIR / "license.txt").write_text(
        "이 폴더의 .wav 는 Tools/BuildGeneratedSounds.py 로 만든 소리입니다.\n"
        "crowd_walk_loop.wav 는 SourceArt/Audio/Footsteps/footsteps_sheet.wav 의 실제 발소리 녹음(HaelDB, CC0)을 섞어 만들고,\n"
        "나머지는 외부 소스 없이 합성했습니다.\n",
        encoding="utf-8",
    )


if __name__ == "__main__":
    main()
