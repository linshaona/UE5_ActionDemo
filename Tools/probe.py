import unreal
paths = ['/Game/ActionDemo/AbilitySystem/Anim/Enemy/Area1/Boss/AM_Death_Boris.AM_Death_Boris','/Game/ActionDemo/AbilitySystem/Anim/Enemy/Area1/Boss/AM_DistantATK_P1.AM_DistantATK_P1','/Game/ActionDemo/AbilitySystem/Anim/Enemy/Area1/Boss/AM_DistantATK_P2.AM_DistantATK_P2','/Game/ActionDemo/AbilitySystem/Anim/Enemy/Area1/Boss/AM_HitReact_Boris.AM_HitReact_Boris','/Game/ActionDemo/AbilitySystem/Anim/Enemy/Area1/Boss/AM_RemoteATK.AM_RemoteATK','/Game/ActionDemo/AbilitySystem/Anim/Enemy/Area1/Boss/AM_SecondaryAbility.AM_SecondaryAbility','/Game/ActionDemo/AbilitySystem/Anim/Enemy/Area1/Boss/AM_Warning.AM_Warning','/Game/ActionDemo/AbilitySystem/Anim/Enemy/Area1/Boss/GB_Primary_A_Montage.GB_Primary_A_Montage','/Game/ActionDemo/AbilitySystem/Anim/Enemy/Area1/Boss/GB_Primary_B_Montage.GB_Primary_B_Montage']
for p in paths:
    o = unreal.load_asset(p)
    if o is None:
        print(p + ' -> None')
        continue
    try:
        print(p.split('/')[-1] + ' len=' + str(round(unreal.AnimationLibrary.get_sequence_length(o) if hasattr(unreal.AnimationLibrary,'get_sequence_length') else o.get_editor_property('sequence_length'), 3)))
    except Exception as e:
        print(p.split('/')[-1] + ' ERR ' + str(e))
