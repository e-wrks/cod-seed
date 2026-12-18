"""Run the earlier inferred two-layer and three-stop programs on this patch."""
from clients import stops, v

# 'fixed' selects b669a29's inferred client transformations.
v.tools['fixed']=v.tools['trial']
stops.reproduce(job for job in v.jobs() if job[0]=='fixed')
stops.reproduce(stops.trials())
