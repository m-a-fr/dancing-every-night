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

if __name__=='__main__':unittest.main()
