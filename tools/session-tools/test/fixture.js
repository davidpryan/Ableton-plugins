// Builds a small Live 12 style set in memory for the tests. The layout follows what
// Live 12 writes (MainTrack, Color, FileRef Path/RelativePath, Scenes, Locators).
'use strict';

let pid = 100;
const at = (tag = 'AutomationTarget') => `<${tag} Id="${pid++}"><LockEnvelope Value="0" /></${tag}>`;
const param = (name, v) => `<${name}><LomId Value="0" /><Manual Value="${v}" />${at()}${at('ModulationTarget')}</${name}>`;
const onoff = (v = true) => `<On><LomId Value="0" /><Manual Value="${v}" />${at()}</On>`;

function fileRef(rel, abs, relType = 3) {
  return `<SampleRef><FileRef><RelativePathType Value="${relType}" /><RelativePath Value="${rel}" /><Path Value="${abs}" /><Type Value="1" /><LivePackName Value="" /><LivePackId Value="" /><OriginalFileSize Value="1000" /><OriginalCrc Value="1" /></FileRef><LastModDate Value="0" /><SourceContext /><SampleUsageHint Value="0" /><DefaultDuration Value="1000" /><DefaultSampleRate Value="48000" /></SampleRef>`;
}

function clip(kind, name, color, sample) {
  if (kind === 'audio') return `<AudioClip Id="0" Time="0"><Name Value="${name}" /><Color Value="${color}" />${sample || ''}<Envelopes><Envelopes /></Envelopes></AudioClip>`;
  return `<MidiClip Id="0" Time="0"><Name Value="${name}" /><Color Value="${color}" /><Notes><KeyTracks /></Notes><Envelopes><Envelopes /></Envelopes></MidiClip>`;
}

function track(tag, o) {
  const sends = (o.sends || [0.0003162277571, 0.0003162277571]).map((v, i) => `<TrackSendHolder Id="${i}">${param('Send', v)}<Active Value="true" /></TrackSendHolder>`).join('');
  const slots = [0, 1].map((i) => `<ClipSlot Id="${i}"><LomId Value="0" /><ClipSlot><Value>${(o.sessionClips || [])[i] || ''}</Value></ClipSlot><HasStop Value="true" /></ClipSlot>`).join('');
  const arr = (o.arrClips || []).join('');
  const seq = tag === 'ReturnTrack' || tag === 'GroupTrack' ? '' : `<MainSequencer><ClipSlotList>${slots}</ClipSlotList><${tag === 'AudioTrack' ? 'Sample' : 'ClipTimeable'}><ArrangerAutomation><Events>${arr}</Events></ArrangerAutomation></${tag === 'AudioTrack' ? 'Sample' : 'ClipTimeable'}></MainSequencer><FreezeSequencer><ClipSlotList /></FreezeSequencer>`;
  return `<${tag} Id="${o.id}" SelectedToolPanel="7">
				<LomId Value="0" />
				<Name><EffectiveName Value="${o.name}" /><UserName Value="${o.user || ''}" /><Annotation Value="" /><MemorizedFirstClipName Value="${o.firstClip || ''}" /></Name>
				<Color Value="${o.color == null ? 20 : o.color}" />
				<AutomationEnvelopes><Envelopes>${o.env ? `<AutomationEnvelope Id="0"><EnvelopeTarget><PointeeId Value="${o.env}" /></EnvelopeTarget></AutomationEnvelope>` : ''}</Envelopes></AutomationEnvelopes>
				<TrackGroupId Value="${o.group || -1}" />
				<Freeze Value="${o.frozen ? 'true' : 'false'}" />
				<DeviceChain>
					<Mixer>${onoff()}<Sends>${sends}</Sends>${param('Speaker', o.muted ? 'false' : 'true')}${param('Volume', o.volume || 1)}${param('Pan', 0)}<SoloSink Value="false" /></Mixer>
					${seq}
					<DeviceChain><Devices>${(o.devices || []).join('')}</Devices><SignalModulations /></DeviceChain>
				</DeviceChain>
			</${tag}>`;
}

const device = (tag, extra = '', on = true) => `<${tag} Id="0"><LomId Value="0" />${onoff(on)}<UserName Value="" />${extra}</${tag}>`;
const vst3 = (name) => `<PluginDevice Id="0"><LomId Value="0" />${onoff()}<UserName Value="" /><PluginDesc><Vst3PluginInfo Id="0"><Name Value="${name}" /><Manufacturer Value="Ol Audio" /></Vst3PluginInfo></PluginDesc></PluginDevice>`;
const rack = (tag, inner) => `<${tag} Id="0"><LomId Value="0" />${onoff()}<UserName Value="" /><Branches><InstrumentBranch Id="0"><DeviceChain><MidiToAudioDeviceChain Id="0"><Devices>${inner.join('')}</Devices></MidiToAudioDeviceChain></DeviceChain></InstrumentBranch></Branches></${tag}>`;

function build() {
  pid = 100;
  const P = '/Users/ol/Music/Night Drive Project';
  const tracks = [
    track('GroupTrack', { id: 10, name: 'Group', user: '' }),
    track('MidiTrack', { id: 11, name: '1-MIDI', group: 10, devices: [device('DrumGroupDevice')], sessionClips: [clip('midi', 'beat A', 3)], sends: [0.5, 0.0003162277571] }),
    track('AudioTrack', { id: 12, name: 'Lead Vox', user: 'Lead Vox', volume: 1.8, devices: [device('Eq8'), device('Compressor2', '', false)], arrClips: [clip('audio', 'take 3', 7, fileRef('Samples/Recorded/take 3.wav', P + '/Samples/Recorded/take 3.wav'))] }),
    track('AudioTrack', { id: 13, name: '3-Audio', arrClips: [clip('audio', 'Amen Break', 7, fileRef('../../Downloads/Amen Break.wav', '/Users/ol/Downloads/Amen Break.wav', 1))] }),
    track('MidiTrack', { id: 14, name: 'Glass Keys', devices: [rack('InstrumentGroupDevice', [vst3('Glass Keys'), device('Reverb')])], sessionClips: [clip('midi', 'chords', 9), clip('midi', 'chords 2', 12)], env: 110 }),
    track('MidiTrack', { id: 15, name: '5-MIDI' }),
    track('ReturnTrack', { id: 2, name: 'A-Reverb', devices: [device('Reverb')] }),
    track('ReturnTrack', { id: 3, name: 'B-Delay', devices: [device('Delay')] }),
  ].join('\n\t\t\t');
  const main = `<MainTrack>
			<LomId Value="0" />
			<Name><EffectiveName Value="Main" /><UserName Value="" /><Annotation Value="" /></Name>
			<Color Value="13" />
			<AutomationEnvelopes><Envelopes /></AutomationEnvelopes>
			<TrackGroupId Value="-1" />
			<DeviceChain>
				<Mixer>${onoff()}<Sends />${param('Speaker', 'true')}${param('Volume', 1.2)}${param('Pan', 0)}${param('Tempo', 92)}${param('TimeSignature', 201)}</Mixer>
				<DeviceChain><Devices>${device('Limiter')}${vst3('Limiter and Meters')}</Devices></DeviceChain>
			</DeviceChain>
		</MainTrack>`;
  const xml = `<?xml version="1.0" encoding="UTF-8"?>
<Ableton MajorVersion="5" MinorVersion="12.0_12049" SchemaChangeCount="7" Creator="Ableton Live 12.1.5" Revision="">
	<LiveSet>
		<NextPointeeId Value="${pid + 5}" />
		<OverwriteProtectionNumber Value="3073" />
		<LomId Value="0" />
		<Tracks>
			${tracks}
		</Tracks>
		${main}
		<SendsPre><SendPreBool Id="0" Value="false" /><SendPreBool Id="1" Value="false" /></SendsPre>
		<Scenes><Scene Id="0"><Name Value="Intro" /></Scene><Scene Id="1"><Name Value="" /></Scene></Scenes>
		<Locators><Locators><Locator Id="0"><LomId Value="0" /><Time Value="32" /><Name Value="Drop" /><Annotation Value="" /><IsSongStart Value="false" /></Locator></Locators></Locators>
		<ScaleInformation><Root Value="9" /><Name Value="Minor" /></ScaleInformation>
		<InKey Value="true" />
	</LiveSet>
</Ableton>
`;
  return xml;
}

module.exports = { build };
