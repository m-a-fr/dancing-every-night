"""Regression checks for musical motif memory, rhythm-aware gestures, the physical pass and per-difficulty travel time."""
import unittest
import random
from types import SimpleNamespace
import mapper

class ArrangerTests(unittest.TestCase):
    def test_new_gestures_have_distinct_touch_relations(self):
        def seq(feel):return mapper.feel_template(feel,6,'L',0,random.Random(1))
        pedal,relay,turn=map(seq,('pedal_return','relay_pair','turnaround'))
        self.assertEqual(pedal[0],pedal[2])
        self.assertNotEqual(pedal[0],pedal[1])
        self.assertEqual(relay[1],relay[2])
        self.assertNotEqual(relay[0][0],relay[1][0])
        self.assertEqual(turn[0],turn[4])
        self.assertEqual(turn[1][0],turn[2][0])
        self.assertEqual(len({tuple(pedal),tuple(relay),tuple(turn)}),3)

    def test_incomplete_gestures_are_not_selected(self):
        a=self.arranger()
        for n,forbidden in ((2,{'pedal_return','relay_pair','turnaround'}),(3,{'pedal_return','turnaround'}),(4,{'turnaround'})):
            for i in range(100):self.assertNotIn(a.choose_feel(0,4,n,False)[0],forbidden)

    def arranger(self, similarity=1.0):
        song=SimpleNamespace(bpm=120,meter=4,bar0=0,sim=lambda a,b,n:similarity,
                             slot=lambda b:{'P':60,'V':False,'K':0.,'S':0.,'E':1.})
        comp=mapper.Composer(song,[],0,32)
        return mapper.Arranger(song,comp.cfg('NORMAL'),'NORMAL',7,
                              dict(repeat=0.,motion=0.,dialog=0.,steady=False,slow=False))

    def test_repeat_memory_keeps_the_original_and_counts_uses(self):
        a=self.arranger();notes=[(b,'CROSS','TAP',None) for b in range(16)]
        a.arrange(notes,0,16,False)
        self.assertEqual(len(a.memory),1)
        self.assertEqual(a.memory[0][3],4)
        self.assertEqual(a.forms['variation'],1)
        self.assertEqual(a.forms['répétition'],2)

    def test_equal_counts_do_not_make_different_rhythms_answers(self):
        a=self.arranger(0.0)
        notes=[(0,'CROSS','TAP',None),(1,'UP','TAP',None),(2,'CIRCLE','TAP',None),
               (4,'CROSS','TAP',None),(5.5,'UP','TAP',None),(7,'CIRCLE','TAP',None)]
        a.arrange(notes,0,8,False)
        self.assertEqual(a.forms['réponse en miroir'],0)

    def test_silence_does_not_advance_the_phrase_as_a_played_bar(self):
        a=self.arranger(0.0)
        notes=[(0,'CROSS','TAP',None),(1,'UP','TAP',None),
               (12,'CIRCLE','TAP',None),(13,'UP','TAP',None)]
        a.arrange(notes,0,16,False)
        self.assertEqual(a.forms['réponse en miroir'],0)
        self.assertEqual(a.forms['cadence'],1)

    def test_oompah_follows_the_metric_position_not_the_note_index(self):
        # 4/4 : basse sur les temps 1 et 3, accords (autre main) sur 2, 4 et les croches
        offs=[0,1,1.5,2,3]
        seq=mapper.feel_template('oompah',5,'L',2,random.Random(3),offs,4)
        for i in (0,3):self.assertEqual(seq[i],('L',2))
        for i in (1,2,4):self.assertEqual(seq[i][0],'R');self.assertNotEqual(seq[i][1],2)
        self.assertNotEqual(seq[1][1],seq[2][1])
        # 3/4 (valse) : seul le temps 1 est fort
        w=mapper.feel_template('oompah',3,'R',0,random.Random(3),[0,1,2],3)
        self.assertEqual(w[0],('R',0));self.assertEqual({h for h,_ in w[1:]},{'L'})

    def test_push_land_lands_on_the_other_hand_at_the_same_height(self):
        offs=[0.5,1,2.5,3,3.5]
        self.assertEqual(mapper.push_pairs(offs,4),[0,2])
        seq=mapper.feel_template('push_land',5,'L',0,random.Random(4),offs,4)
        for i in mapper.push_pairs(offs,4):
            self.assertEqual(seq[i][0],'L');self.assertEqual(seq[i+1][0],'R');self.assertEqual(seq[i][1],seq[i+1][1])
        self.assertEqual(mapper.push_pairs([0,1,2,3],4),[])           # pas de contretemps : rien à pousser
        self.assertEqual(mapper.push_pairs([0.5,2,3],4),[])           # la note suivante est trop loin (1,5 temps)

    def test_rhythm_gestures_need_matching_rhythm(self):
        a=self.arranger();a.palette={'oompah':5.0,'push_land':5.0,'alternate':1e-6}
        for offs,allowed in (([0,1,2,3],{'oompah'}),([0.5,1,2],{'oompah','push_land'}),([0.5,1.5,2.5],set()),([0.5,1,2,3],{'oompah','push_land'})):
            got={a.choose_feel(0,4,len(offs),False,offs)[0] for _ in range(80)}
            self.assertTrue((got-{'alternate'})<=allowed,got)
            self.assertEqual(bool(allowed),bool(got-{'alternate'}),got)
        for offs in ([1,3,3.5],[0,2],None):                  # pas de contraste temps fort / entre les temps, ou trop court
            got={a.choose_feel(0,4,len(offs or [0,1,2]),False,offs)[0] for _ in range(60)}
            self.assertNotIn('oompah',got)
        self.assertNotIn('push_land',{a.choose_feel(0,4,3,False,[0,1,2])[0] for _ in range(60)})

    def test_contour_places_buttons_by_pitch(self):
        pos=mapper.contour_positions([60,64,67,72,60])
        self.assertEqual(pos[3],0);self.assertEqual(pos[0],2);self.assertEqual(pos[4],2)          # le plus aigu en haut, le plus grave en bas
        for a,b in zip(range(5),range(1,5)):
            pa,pb=[60,64,67,72,60][a],[60,64,67,72,60][b]
            if pb>pa:self.assertLessEqual(pos[b],pos[a])                                        # monte : le bouton monte (ou reste)
            if pb<pa:self.assertGreaterEqual(pos[b],pos[a])
        self.assertEqual(mapper.contour_positions([60,60,60]),[1,1,1])                         # pas de ligne : milieu
        self.assertEqual(mapper.contour_positions([0,60,0,72]),[1,2,2,0])                      # sans hauteur : on garde la précédente
        seq=mapper.feel_template('contour',4,'L',1,random.Random(1),None,4,[60,64,67,72])
        self.assertEqual({h for h,_ in seq},{'L'});self.assertEqual([q for _,q in seq],mapper.contour_positions([60,64,67,72]))

    def test_orbit_walks_the_ring_of_buttons(self):
        for seed in range(6):
            seq=mapper.feel_template('orbit',6,'L',0,random.Random(seed))
            self.assertEqual(len(set(seq)),6)                                                   # les six boutons, une fois chacun
            idx=[mapper.RING.index(x) for x in seq]
            steps={(b-a)%6 for a,b in zip(idx,idx[1:])}
            self.assertIn(steps,({1},{5}))                                                      # toujours le voisin, dans un seul sens

    def test_new_gestures_are_offered_only_with_their_material(self):
        a=self.arranger();a.palette={'contour':5.0,'orbit':5.0,'alternate':1e-6}
        up=[60,64,67,72]
        got={a.choose_feel(0,4,4,False,[0,1,2,3],up)[0] for _ in range(60)}
        self.assertIn('contour',got)
        flat={a.choose_feel(0,4,4,False,[0,1,2,3],[60,60,61,60])[0] for _ in range(60)}
        self.assertNotIn('contour',flat);self.assertNotIn('contour',{a.choose_feel(0,4,4,False,[0,1,2,3],None)[0] for _ in range(40)})
        self.assertNotIn('contour',{a.choose_feel(0,4,3,False,[0,1,2],[60,0,72])[0] for _ in range(40)})   # deux hauteurs connues seulement
        packed={a.choose_feel(0,4,4,False,[0,.25,.5,.75],up)[0] for _ in range(60)}
        self.assertNotIn('orbit',packed)                                                         # trop serrées pour enchaîner une même main
        a.name='EASY'
        self.assertNotIn('orbit',{a.choose_feel(0,4,4,False,[0,1,2,3],up)[0] for _ in range(40)})

    def test_double_tap_repeats_a_button_then_moves_to_the_neighbour(self):
        offs=[0,1,2,3,3.5,4.5]
        self.assertEqual(mapper.tap_pairs(offs),[(0,1),(2,3),(4,5)])
        self.assertEqual(mapper.tap_pairs([0,2,4]),[])                       # trop éloignées
        self.assertEqual(mapper.tap_pairs([0,.5,1.5],.75),[(1,2)])           # écart minimal d'un même bouton respecté
        seq=mapper.feel_template('doubletap',6,'L',0,random.Random(2),offs,4)
        for a,b in mapper.tap_pairs(offs):self.assertEqual(seq[a],seq[b])
        self.assertEqual(seq[0][0],seq[2][0]);self.assertNotEqual(seq[0][1],seq[2][1])
        self.assertNotEqual(seq[2][0],seq[4][0]);self.assertEqual(seq[2][1],seq[4][1])   # l'autre main reprend à la même hauteur

    def test_hand_switches_keep_the_height_when_notes_are_close(self):
        seq=[('L',0),('R',2),('R',1),('L',2)]
        out=mapper.level_switches(seq,[0,.5,1,1.5])
        for (h1,p1),(h2,p2) in zip(out,out[1:]):
            if h1!=h2:self.assertEqual(p1,p2)
        self.assertNotEqual(out[1][1],out[2][1])                             # la suite d'une main garde son mouvement
        self.assertEqual(mapper.level_switches(seq[:2],[0,2]),seq[:2])        # note éloignée : libre
        self.assertEqual(mapper.level_switches([('R',2)],[0],('L',0,-.5)),[('R',0)])     # jointure avec la mesure d'avant

    def test_tresillo_walks_the_arc_and_changes_hand_after_passing_notes(self):
        self.assertEqual(mapper.tresillo_accents([0,1.5,3],4),[0,1,2])
        self.assertEqual(mapper.tresillo_accents([0,1,3],4),[]);self.assertEqual(mapper.tresillo_accents([0,1.5,3],3),[])
        self.assertEqual(mapper.feel_template('tresillo',3,'L',0,random.Random(1),[0,1.5,3],4),[('L',0),('L',1),('L',2)])
        offs=[0,.5,1.5,2,3]
        seq=mapper.feel_template('tresillo',5,'L',0,random.Random(1),offs,4)
        self.assertEqual(seq,[('L',0),('R',0),('R',1),('L',1),('L',2)])
        self.assertEqual(mapper.level_switches(seq,offs),seq)               # on change toujours de main à hauteur égale

    def test_runup_climbs_into_the_next_bar(self):
        self.assertEqual(mapper.runup_start([0,1,3,3.5],4),2)
        self.assertIsNone(mapper.runup_start([0,1,2,3],4));self.assertIsNone(mapper.runup_start([0,2.5,3.5],4))
        seq=mapper.feel_template('runup',5,'L',0,random.Random(1),[0,1,2.5,3,3.5],4)
        self.assertEqual(seq,[('R',2),('R',2),('L',2),('L',1),('L',0)])

    def test_breath_answers_with_the_other_hand_after_a_silence(self):
        self.assertEqual(mapper.breath_split([0,.5,2.5,3]),2)
        self.assertIsNone(mapper.breath_split([0,1,2,3]));self.assertIsNone(mapper.breath_split([0,2,3]))
        seq=mapper.feel_template('breath',4,'L',1,random.Random(5),[0,.5,2.5,3],4)
        self.assertEqual([h for h,_ in seq],['L','L','R','R'])
        self.assertEqual([p for _,p in seq[:2]],[p for _,p in seq[2:]])

    def test_a_run_created_at_a_section_join_is_trimmed(self):
        notes=[(i*.25,'UP' if i%2 else 'CIRCLE','TAP',None) for i in range(9)]
        out=mapper.physical_pass(notes,'HARD',120)
        self.assertEqual(len([n for n in out if n[0]<1.6]),mapper.SIMPLE['HARD']['max_run'])

    def test_sweep_travels_without_crossing(self):
        seq=mapper.feel_template('sweep',6,'L',0,random.Random(1))
        self.assertEqual([p for _,p in seq],[0,0,1,1,2,2])
        self.assertEqual(mapper.level_switches(seq,[i*.5 for i in range(6)]),seq)

    def test_doubles_are_level_except_on_expert_and_ladders_move_one_step(self):
        for name in ('EASY','NORMAL','HARD'):
            for seed in range(30):
                a,b=mapper.double_pair([],4,'DOWN',name,random.Random(seed))
                self.assertEqual(mapper.POS_OF[a],mapper.POS_OF[b])
        pairs={mapper.double_pair([],4,'UP','EXPERT',random.Random(s)) for s in range(60)}
        self.assertIn(('UP','TRIANGLE'),pairs);self.assertIn(('UP','CROSS'),pairs)
        near=[(3,'TRIANGLE','DOUBLE','UP')]
        self.assertEqual(mapper.double_pair(near,4,'DOWN','HARD',random.Random(1)),('LEFT','CIRCLE'))   # jamais haut -> bas

    def composer(self):
        song=SimpleNamespace(bpm=120,meter=4,bar0=0,db=[0.]*80,
                             slot=lambda b:{'P':0,'V':False,'K':1.,'S':1.,'H':0.,'E':1.})
        return mapper.Composer(song,[],0,64)

    def test_added_doubles_follow_the_share_and_need_free_time(self):
        c=self.composer();stats=__import__('collections').Counter()
        notes=[(float(b),'UP' if b%2 else 'CIRCLE','TAP',None) for b in range(32)]+[(32.25,'UP','TAP',None),(32.5,'CROSS','TAP',None)]
        c.add_share_doubles(notes,'HARD',c.cfg('HARD'),0,32,3,random.Random(5),stats)
        dbl=[n for n in notes if n[2]=='DOUBLE']
        self.assertTrue(3<=len(dbl)<=7,len(dbl));self.assertEqual(len(notes),34)       # des appuis changés, aucune note en plus
        for b,right,_,left in dbl:
            self.assertIn(right,mapper.RIGHT);self.assertIn(left,mapper.LEFT);self.assertEqual(mapper.POS_OF[right],mapper.POS_OF[left])
        crowded=[(b/4,'UP','TAP',None) for b in range(64)]
        c.add_share_doubles(crowded,'EXPERT',c.cfg('EXPERT'),0,16,3,random.Random(5),stats)
        self.assertFalse([n for n in crowded if n[2]=='DOUBLE'])                       # 125 ms : pas de place

    def test_added_scratches_keep_their_clearance(self):
        c=self.composer();stats=__import__('collections').Counter()
        notes=[(float(b),'UP','TAP',None) for b in range(64)]
        c.add_share_scratches(notes,'EXPERT',0,64,3,stats)
        sc=[n for n in notes if n[2]=='SCRATCH']
        self.assertTrue(4<=len(sc)<=8,len(sc));self.assertEqual(len(notes),64)
        for s in sc:self.assertTrue(mapper.neighbours_clear(notes,s[0],mapper.SCRATCH_CLEAR_MS['EXPERT']/500))
        easy=[(float(b),'UP','TAP',None) for b in range(64)]
        c.add_share_scratches(easy,'EASY',0,64,3,stats)
        self.assertEqual({n[2] for n in easy},{'TAP'})

    def test_easy_double_too_close_to_its_neighbour_is_not_kept(self):
        out=mapper.physical_pass([(0,'UP','TAP',None),(.5,'TRIANGLE','DOUBLE','UP')],'EASY',120)
        self.assertEqual(len(out),1);self.assertNotEqual(out[0][2],'DOUBLE')

    def test_soft_copy_keeps_buttons_where_notes_return(self):
        src=[('L',0),('R',1),('L',2)]
        seq,hit=mapper.soft_copy([0,4,8],src,[0,4,6,8])
        self.assertEqual(seq[0],src[0]);self.assertEqual(seq[1],src[1]);self.assertEqual(seq[3],src[2])
        self.assertIn(seq[2],src);self.assertAlmostEqual(hit,0.75)
        self.assertAlmostEqual(mapper.rhythm_overlap([0,4,8],[0,4,12]),0.5)

    def test_phrase_returns_follow_harmony_and_melody(self):
        import numpy as np
        rng=np.random.default_rng(3);W=4;nb=96
        verse=rng.random((16,12));chorus=rng.random((16,12))
        chroma=np.vstack([verse,chorus,rng.random((16,12)),verse,chorus,rng.random((16,12))])
        slot=lambda b:{'P':60+int(b)%7}
        song=SimpleNamespace(meter=W,bar0=0,chroma=chroma,slot=slot)
        r=mapper.phrase_returns(song,0,nb)
        self.assertEqual(r.get(48),0);self.assertEqual(r.get(60),12);self.assertEqual(r.get(64),16)
        self.assertNotIn(32,r)                                              # une phrase nouvelle ne revient pas
        song.slot=lambda b:{'P':60+(int(b)*5 if b>=48 else int(b))%12}      # même harmonie, autre mélodie
        self.assertNotIn(48,mapper.phrase_returns(song,0,nb))

    def test_a_musical_return_replays_the_first_buttons(self):
        a=self.arranger(0.0);a.song.returns={8:0}
        notes=[(b,'CROSS','TAP',None) for b in (0,1,2,3)]+[(b,'CROSS','TAP',None) for b in (8,9,10,11)]
        a.arrange(notes,0,12,False)
        first=[n[1] for n in notes if n[0]<4];again=[n[1] for n in notes if n[0]>=8]
        self.assertEqual(first,again);self.assertEqual(a.forms['reprise de la musique'],1)

    def test_shared_notes_keep_the_easier_level_hands(self):
        a=self.arranger(0.0);a.below={0:('R',2),2:('L',0)}
        notes=[(b,'UP','TAP',None) for b in (0,1,2,3)]
        a.arrange(notes,0,4,False)
        got={n[0]:n[1] for n in notes}
        self.assertEqual(got[0],'CROSS');self.assertEqual(got[2],'UP')
        self.assertEqual(a.shared['gardées'],2)

    def test_kit_gives_each_instrument_its_own_button(self):
        kick=dict(inst='kick',voice=False,pitch=0,loud=1.);snare=dict(inst='snare',voice=False,pitch=0,loud=1.)
        hat=dict(inst='hat',voice=False,pitch=0,loud=1.)
        info=[kick,hat,snare,hat]
        self.assertEqual(mapper.kit_seq(info),[('L',2),('R',0),('R',1),('R',0)])
        self.assertTrue(mapper.kit_ok(info,[0,1,2,3],.5,.5))
        self.assertFalse(mapper.kit_ok([kick,snare],[0,1],.5,.5))                     # deux notes : trop mince
        self.assertFalse(mapper.kit_ok([kick,kick,kick],[0,1,2],.5,.5))              # un seul instrument : pas de batterie
        self.assertFalse(mapper.kit_ok([hat,hat],[0,.25],.5,.5))                     # même bouton trop serré
        self.assertEqual(mapper.attack_info({'K':.9,'S':.1,'H':.2,'E':3.,'V':False,'P':0})['inst'],'kick')
        self.assertIsNone(mapper.attack_info({'K':.1,'S':.1,'H':.1})['inst'])

    def test_two_voices_split_the_hands_by_sound_source(self):
        v=lambda p:dict(inst=None,voice=True,pitch=p,loud=1.);d=lambda i:dict(inst=i,voice=False,pitch=0,loud=1.)
        info=[d('kick'),v(60),d('snare'),v(72)]
        seq=mapper.voices_seq(info)
        self.assertEqual([h for h,_ in seq],['L','R','L','R']);self.assertEqual(seq[0],('L',2));self.assertEqual(seq[2],('L',1))
        self.assertGreater(seq[1][1],seq[3][1])                                         # la voix aiguë est plus haut
        self.assertTrue(mapper.voices_ok(info,[0,1,2,3],.5,.5));self.assertFalse(mapper.voices_ok(info[:2],[0,1],.5,.5))

    def test_weight_follows_loudness_and_needs_a_contrast(self):
        mk=lambda e:dict(inst=None,voice=False,pitch=0,loud=e)
        self.assertEqual(mapper.weight_rows([mk(9),mk(1),mk(5),mk(9)]),[2,0,1,2])
        self.assertIsNone(mapper.weight_rows([mk(5),mk(5.5),mk(5)]))                    # trop plat

    def test_piano_keeps_the_same_button_for_the_same_note_all_song(self):
        terc=(60,67)
        self.assertEqual(mapper.piano_rows([55,64,72],terc),[2,1,0])
        self.assertEqual(mapper.piano_rows([72,0,55],terc),[0,0,2])                      # sans hauteur : on garde la précédente
        a=mapper.feel_template('clavier',3,'L',0,random.Random(1),None,4,[55,64,72],0.5,dict(terc=terc))
        self.assertEqual(a,[('R',2),('R',1),('R',0)])

    def test_canon_needs_a_repeating_melodic_figure(self):
        self.assertEqual(mapper.canon_period([60,62,60,62,60,62]),2);self.assertEqual(mapper.canon_period([60,62,64,62,64,66]),3)
        self.assertIsNone(mapper.canon_period([60,67,61,72,59]));self.assertIsNone(mapper.canon_period([60,62,0,62,64,66]))
        seq=mapper.feel_template('canon',6,'L',0,random.Random(1),None,4,[60,62,60,62,60,62])
        self.assertEqual({h for h,_ in seq[0::2]},{'L'});self.assertEqual({h for h,_ in seq[1::2]},{'R'})

    def test_hemiola_plays_two_pulses_in_waltz_time(self):
        self.assertTrue(mapper.hemiola_ok([0,1,1.5,2],3));self.assertFalse(mapper.hemiola_ok([0,1,1.5,2],4))
        self.assertFalse(mapper.hemiola_ok([0,1,2],3))
        self.assertEqual(mapper.hemiola_seq([0,1,1.5,2]),[('R',0),('L',2),('R',1),('L',2)])

    def test_bounce_follows_shrinking_gaps(self):
        self.assertEqual(mapper.bounce_run([0,1,1.5,1.75,1.875],.1),(0,5))
        self.assertIsNone(mapper.bounce_run([0,1,2,3,4],.1));self.assertIsNone(mapper.bounce_run([0,1,1.5,1.75],.5))
        seq=mapper.feel_template('rebond',5,'L',0,random.Random(1),[0,1,1.5,1.75,1.875],4,None,.5,dict(gap_b=.1))
        self.assertEqual([p for _,p in seq],[0,2,0,1,1])                                 # l'amplitude se resserre vers le milieu

    def test_scissors_move_in_opposite_directions(self):
        seq=mapper.feel_template('ciseaux',6,'L',0,random.Random(1))
        left=[p for h,p in seq if h=='L'];right=[p for h,p in seq if h=='R']
        self.assertEqual(left,[2,1,0]);self.assertEqual(right,[0,1,2])

    def test_drop_sweeps_from_the_top_without_crossing(self):
        seq=mapper.feel_template('chute',6,'L',0,random.Random(1))
        self.assertEqual([p for _,p in seq],[0,0,1,1,2,2]);self.assertEqual(mapper.level_switches(seq,[i*.5 for i in range(6)]),seq)

    def test_opening_walks_the_arc_from_the_double(self):
        self.assertEqual(mapper.opening_after([0,1,2,3],(0.0,0),.5),[1,2,3])
        self.assertEqual(mapper.opening_after([0,.25,.5],(0.0,0),.5),[])                 # trop serré pour une seule main
        self.assertEqual(mapper.opening_after([0,1],None,.5),[])
        seq=mapper.feel_template('ouverture',4,'L',1,random.Random(1),[0,1,2,3],4,None,.5,dict(dbl=(0.0,0),same_b=.5))
        self.assertEqual([p for _,p in seq[1:]],[1,2,2])

    def test_step_repeats_one_rung_of_the_arc(self):
        self.assertEqual(mapper.step_variant([0,1,2,3],.5,.5),'A');self.assertEqual(mapper.step_variant([0,.5,1.5,2.5],.5,1),'B')
        self.assertIsNone(mapper.step_variant([0,.5,1,1.5],.5,1))
        seq=mapper.feel_template('palier',4,'L',0,random.Random(1),[0,1,2,3],4,None,.5,dict(same_b=.5))
        self.assertEqual([p for _,p in seq],[0,0,1,2])

    def test_energy_trend_needs_a_steady_climb_or_fall(self):
        self.assertEqual(mapper.energy_trend([-9,-7,-5,-3]),1);self.assertEqual(mapper.energy_trend([-3,-5,-7,-9]),-1)
        self.assertEqual(mapper.energy_trend([-9,-3,-9,-3]),0);self.assertEqual(mapper.energy_trend([-9,-8,-8,-7]),0)
        self.assertEqual(mapper.energy_trend([-9,None,-5,-3]),0)

    def test_physical_pass_never_leaves_two_hands_in_conflict(self):
        P=mapper.physical_pass
        # la main qui tient ne joue rien d'autre ; une double pendant la tenue devient l'appui de l'autre main
        notes=[(0,'UP','HOLD',4),(1,'LEFT','TAP',None),(2,'CROSS','DOUBLE','DOWN'),(3,'TRIANGLE','TAP',None)]
        out=P(list(notes),'HARD',120)
        self.assertNotIn((1,'LEFT','TAP',None),out)
        self.assertIn((2,'CROSS','TAP',None),out)
        self.assertIn((3,'TRIANGLE','TAP',None),out)
        # la fin d'une tenue est tolérante (dernier quart de temps)
        self.assertIn((3.9,'LEFT','TAP',None),P([(0,'UP','HOLD',4),(3.9,'LEFT','TAP',None)],'HARD',120))
        # scratch : un appui trop proche est retiré, le scratch reste
        out=P([(8,'UP','TAP',None),(9.5,'CROSS','TAP',None),(10,'SCRATCH','SCRATCH','CW'),(14,'UP','TAP',None)],'NORMAL',120)
        self.assertIn((10,'SCRATCH','SCRATCH','CW'),out);self.assertNotIn((9.5,'CROSS','TAP',None),out)
        self.assertIn((8,'UP','TAP',None),out)
        # une double garde son temps libre en EXPERT
        out=P([(4,'CROSS','DOUBLE','UP'),(4.3,'LEFT','TAP',None),(8,'DOWN','TAP',None)],'EXPERT',120)
        self.assertEqual([n[2] for n in out if n[0]<5],['DOUBLE'])

    def test_physical_pass_thins_a_peak_above_the_ceiling_only(self):
        sparse=[(b,'UP' if b%2 else 'CROSS','TAP',None) for b in range(0,40,2)]       # 1 note/s à 120 BPM, juste le plafond EASY
        self.assertEqual(len(mapper.physical_pass(list(sparse),'EASY',120)),len(sparse))
        dense=[(b*0.5,'UP' if b%2 else 'CROSS','TAP',None) for b in range(0,80)]      # 2 notes/s : au-dessus de 1,35 x 1,0
        out=mapper.physical_pass(list(dense),'EASY',120)
        self.assertLess(len(out),len(dense))
        win=[n for n in out if 0<=n[0]<20]                                            # 10 s = 20 temps
        self.assertLessEqual(len(win),mapper.SIMPLE['EASY']['max_nps']*mapper.PEAK_SLACK*10+1)

    def test_travel_bounds_and_legacy_default(self):
        for bpm in (80,120,170,240):
            vals=[mapper.approach_ms_for(bpm) for d in mapper.DIFF]
            self.assertEqual(vals,[1500]*4)
            self.assertEqual(mapper.approach_ms_for(bpm),1500)
            for d,ms in zip(mapper.DIFF,vals):
                txt=mapper.chart_text(dict(id='test',title='test',audio='audio.ogg'),d,[],{},bpm,0)
                self.assertEqual(('APPROACH_MS '+str(ms)) in txt,ms!=1500)
                self.assertGreaterEqual(mapper.same_lane_beats(bpm,ms)*60000/bpm,ms*.18-1e-6)

    def test_author_choices_do_not_impose_a_difficulty_ladder(self):
        song=SimpleNamespace(bpm=120,meter=4,slot=lambda b:None)
        comp=mapper.Composer(song,[],0,16)
        comp.approach_by_difficulty=dict(NORMAL=1400,EXPERT=1600)
        self.assertEqual([comp.cfg(d)['approach_ms'] for d in mapper.DIFF],[1500,1400,1500,1600])
        self.assertEqual(mapper.parse_approach('expert=1600'),('EXPERT',1600))
        for bad in ('EXPERT=50','EXPERT=5001','HERO=1500','EASY=no'):
            with self.assertRaises(mapper.argparse.ArgumentTypeError):mapper.parse_approach(bad)

    def test_longer_travel_removes_overlapping_same_lane_notes(self):
        notes=[(0.,'CROSS','TAP',None),(.6,'CROSS','TAP',None)]
        self.assertEqual(len(mapper.fix(list(notes),120,1500)),2)
        self.assertEqual(len(mapper.fix(list(notes),120,1700)),1)


class SilenceTests(unittest.TestCase):
    def test_notes_in_real_silence_are_dropped_but_soft_passages_stay(self):
        db=mapper.np.array([0.]*4+[-40.]*4+[-25.]*4)                 # temps 4-7 : silence ; 8-11 : nuance douce
        notes=[(1,'UP','TAP',None),(5,'UP','TAP',None),(6,'CROSS','HOLD',2),(9,'LEFT','TAP',None),(5,'SCRATCH','SCRATCH','CW'),(40,'UP','TAP',None)]
        st=mapper.collections.Counter()
        out=mapper.drop_silent(notes,db,st)
        self.assertEqual(sorted(n[0] for n in out),[1,5,9,40]);self.assertEqual(st['note dans le silence retirée'],2)
        self.assertIn((5,'SCRATCH','SCRATCH','CW'),out)             # le scratch reste ; 40 est hors tableau : conservé


class SectionTests(unittest.TestCase):
    def test_section_names_never_run_out(self):
        g=mapper.section_letters();names=[next(g) for _ in range(80)]
        self.assertEqual(names[:3],['A','B','C']);self.assertEqual(names[25:28],['Z','AA','AB'])
        self.assertEqual(len(set(names)),80)


class PhaseTests(unittest.TestCase):
    """Temps ou contretemps : la décision ne dépend pas de la seule grosse caisse."""

    def env(self, fps, dur, times, level, base=0.05):
        e=[base]*int(fps*dur)
        for t in times:e[int(round(t*fps))]=level
        return mapper.np.array(e)

    def cues(self, beat_level, off_level, kick_beat=1.0, kick_off=1.0, bpm=120, phase=0.5):
        fps,dur=172.0,60.0;L=60.0/bpm
        beats=[phase+k*L for k in range(int((dur-phase)/L)-1)];offs=[b+L/2 for b in beats]
        on=self.env(fps,dur,beats,beat_level)+self.env(fps,dur,offs,off_level)-0.05
        low=self.env(fps,dur,beats,kick_beat)+self.env(fps,dur,offs,kick_off)-0.05
        return mapper.phase_cues(on,low,on,fps,bpm,phase)

    def test_attacks_on_the_beat_give_a_positive_score(self):
        c=self.cues(1.0,0.4,1.0,0.3)
        self.assertGreater(c['all'],1.5);self.assertGreater(mapper.phase_score(c),mapper.PHASE_DECISIVE)

    def test_attacks_on_the_off_beat_give_a_negative_score(self):
        c=self.cues(0.4,1.0,1.0,1.0)           # pas de grosse caisse : tout vient des autres attaques
        self.assertLess(c['all'],0.88);self.assertLessEqual(mapper.phase_score(c),-mapper.PHASE_DECISIVE)

    def test_a_decisive_kick_outweighs_a_louder_off_beat(self):
        # grosse caisse nette sur les temps, guitare plus forte sur les contretemps : on garde les temps (à vérifier à l'écoute)
        c=self.cues(0.8,1.0,1.0,0.2)
        self.assertGreaterEqual(c['kick'],1.3);self.assertLess(abs(mapper.phase_score(c)),mapper.PHASE_DECISIVE)

    def test_balanced_attacks_stay_ambiguous(self):
        c=self.cues(1.0,1.0)
        self.assertLess(abs(mapper.phase_score(c)),mapper.PHASE_DECISIVE)

    def test_score_follows_the_phase_it_is_given(self):
        # les mêmes attaques jugées avec la grille décalée d'une demi-pulsation donnent le score opposé
        fps,dur,bpm=172.0,60.0,120;L=0.5
        beats=[0.5+k*L for k in range(int((dur-0.5)/L)-1)]
        on=self.env(fps,dur,beats,1.0);low=self.env(fps,dur,beats,1.0)
        a=mapper.phase_score(mapper.phase_cues(on,low,on,fps,bpm,0.5))
        b=mapper.phase_score(mapper.phase_cues(on,low,on,fps,bpm,0.5+L/2))
        self.assertGreater(a,0);self.assertLess(b,0)

class NineAdditionsTests(unittest.TestCase):
    def song(self, **kw):
        d = dict(tslots=[], slots=[], bar0=0, meter=4, bpm=120)
        d.update(kw)
        return SimpleNamespace(**d)

    def test_swing_is_told_from_straight_eighths(self):
        import numpy as np
        L = 0.5
        beats = np.arange(300) * L
        straight = np.sort(np.concatenate([beats, beats + L / 2]))
        swung = np.sort(np.concatenate([beats, beats + L * 2 / 3]))
        full = np.sort(np.concatenate([beats, beats + L / 3, beats + L * 2 / 3]))
        self.assertEqual(mapper.swing_feel(straight, 0.0, L), "straight")
        self.assertEqual(mapper.swing_feel(swung, 0.0, L), "swing")
        self.assertEqual(mapper.swing_feel(full, 0.0, L), "triplet")
        self.assertEqual(mapper.swing_feel(beats[:20], 0.0, L), "straight")

    def test_a_third_of_a_beat_reads_its_own_slot_only_on_swung_songs(self):
        song = self.song(slots=[{"n": i} for i in range(16)], tslots=[{"t": i} for i in range(12)])
        self.assertEqual(mapper.Song.slot(song, 1 + 2 / 3), {"t": 5})
        self.assertEqual(mapper.Song.slot(song, 1.5), {"n": 6})
        song.tslots = []
        self.assertEqual(mapper.Song.slot(song, 1 + 2 / 3), {"n": 7})
        self.assertEqual(mapper.metric(2 / 3), 0.5)

    def test_triplets_alternate_hands_across_the_three_heights(self):
        offs = [0, 1 / 3, 2 / 3, 1, 4 / 3, 5 / 3]
        self.assertEqual(mapper.triplet_runs(offs), [(0, 6)])
        self.assertEqual(mapper.triplet_runs([0, .5, 1, 1.5]), [])
        seq = mapper.triplet_seq(offs, "L", 0)
        self.assertEqual([h for h, _ in seq], list("LRLRLR"))
        self.assertEqual([p for _, p in seq], [0, 1, 2, 0, 1, 2])

    def test_a_repeated_figure_one_step_higher_moves_up_one_row(self):
        self.assertEqual(mapper.sequence_parts([60, 64, 62, 66]), (2, 1))
        self.assertEqual(mapper.sequence_parts([64, 60, 62, 58]), (2, -1))
        self.assertIsNone(mapper.sequence_parts([60, 64, 60, 64]))
        self.assertIsNone(mapper.sequence_parts([60, 64, 62, 59]))
        seq = mapper.sequence_seq([60, 64, 62, 66], [0, 1, 2, 3], "L", .5, .5)
        self.assertEqual([p for _, p in seq[2:]], [p - 1 for _, p in seq[:2]])

    def test_an_echo_keeps_its_button_then_moves_next_door(self):
        hit = lambda e: dict(loud=e)
        info, offs, ps = [hit(1.0), hit(.6), hit(.3)], [0, .5, 1], [60, 60, 60]
        self.assertEqual(mapper.echo_groups(info, offs, ps, .5), [0])
        self.assertEqual(mapper.echo_groups([hit(1.0), hit(.9), hit(.8)], offs, ps, .5), [])
        self.assertEqual(mapper.echo_groups(info, offs, [60, 64, 60], .5), [])
        seq = mapper.echo_seq(info, offs, ps, "R", 1, 0, .5)
        self.assertEqual(seq, [("R", 1), ("R", 1), ("R", 0)])

    def test_melody_direction_ignores_small_moves(self):
        self.assertEqual(mapper.melody_slope([60, 0, 64]), 1)
        self.assertEqual(mapper.melody_slope([64, 62, 60]), -1)
        self.assertEqual(mapper.melody_slope([60, 61]), 0)

    def test_a_pickup_comes_next_to_the_button_it_leads_to(self):
        arr = SimpleNamespace(song=self.song(), cfg=dict(same=.5), below={}, forms=__import__("collections").Counter(),
                              jack_beats=lambda: .5)
        out = [(3.0, "UP", "TAP", None), (4.0, "DOWN", "TAP", None)]
        mapper.Arranger.approach(arr, out, [4.0])
        self.assertEqual(out[0][1], "LEFT")
        out = [(1.0, "UP", "TAP", None), (4.0, "DOWN", "TAP", None)]
        mapper.Arranger.approach(arr, out, [4.0])
        self.assertEqual(out[0][1], "UP")

    def test_release_hit_and_relay(self):
        hits = {4.0: dict(K=1.0, S=0.0, V=False, P=0), 0.0: dict(P=60), 2.0: dict(P=64, K=0, S=0, V=False)}
        comp = SimpleNamespace(song=SimpleNamespace(slot=hits.get))
        notes = [(2.0, "UP", "HOLD", 2.0)]
        stats = __import__("collections").Counter()
        mapper.Composer.add_release_hits(comp, notes, "HARD", 0, 16, stats)
        self.assertEqual(notes[-1], (4.0, mapper.MIRROR["UP"], "TAP", None))
        notes = [(0.0, "UP", "HOLD", 2.0), (2.0, "UP", "HOLD", 2.0)]
        mapper.Composer.relay_holds(comp, notes, dict(same=.5), stats)
        self.assertEqual(notes[1][1], mapper.MIRROR["UP"])

    def test_bass_hold_needs_a_still_harmony_under_a_moving_melody(self):
        import numpy as np
        sung = {x / 4: dict(V=x % 4 == 0, P=60 + (x // 4) * 4) for x in range(16)}
        song = SimpleNamespace(D=np.ones((8, 8)), nb=8, slot=sung.get)
        comp = SimpleNamespace(song=song)
        self.assertEqual(mapper.Composer.pad_len(comp, 0.0), 4)
        song.D = np.eye(8)
        self.assertEqual(mapper.Composer.pad_len(comp, 0.0), 0)


if __name__=='__main__':unittest.main()
