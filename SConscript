from building import *

cwd = GetCurrentDir()

group = SConscript(cwd + '/LiteType/SConscript')

if GetDepend('PKG_USING_LITETYPE_SAMPLE'):
    list = os.listdir(cwd)
    for item in list:
        if os.path.isfile(os.path.join(cwd, item, 'SConscript')):
            group = group + SConscript(os.path.join(cwd, item, 'SConscript'))

Return('group')
