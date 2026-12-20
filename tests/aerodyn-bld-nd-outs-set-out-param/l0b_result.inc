! Write only defined values. Both capture and replay use this layout.
if (ErrStat2 /= 0 .or. p%BldNd_TotNumOuts <= 0) error stop 'failed or empty setup'
if (lbound(p%BldNd_OutParam,1) /= 1 .or. size(p%BldNd_OutParam) /= p%BldNd_NumOuts) error stop 'channel bounds'
if (lbound(p%BldNd_BlOutNd,1) /= 1 .or. size(p%BldNd_BlOutNd) /= p%NumBlNds) error stop 'node bounds'
write(stream) 6,'counts','i4',1,5,ErrStat2,p%BldNd_BladesOut,p%BldNd_NumNodesOut,p%BldNd_NumOuts,p%BldNd_TotNumOuts
write(stream) 7,'message','c1',1,len(ErrMsg2),ErrMsg2
write(stream) 5,'nodes','i4',1,p%BldNd_NumNodesOut,p%BldNd_BlOutNd(:p%BldNd_NumNodesOut)
write(stream) 3,'ids','i4',1,p%BldNd_NumOuts,p%BldNd_OutParam%Indx
write(stream) 5,'signs','i4',1,p%BldNd_NumOuts,p%BldNd_OutParam%SignM
write(stream) 5,'names','c1',2,len(p%BldNd_OutParam(1)%Name),p%BldNd_NumOuts,p%BldNd_OutParam%Name
write(stream) 5,'units','c1',2,len(p%BldNd_OutParam(1)%Units),p%BldNd_NumOuts,p%BldNd_OutParam%Units
