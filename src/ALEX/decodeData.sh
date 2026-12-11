#!/bin/bash

#for i in {60..62..2}
#do
#	../ZCU106/decoder -E -f 0 < ./output_EICROC0/chargeScanData/vth_global_350_q_inj_${i}_vthcor_0_vrefcor_90.dta > ./output_EICROC0/chargeScanData/vth_global_350_q_inj_${i}_vthcor_0_vrefcor_90.tonko
#done

echo "Calibrated threshold scan"
echo "Using Vth = ${1}"

    echo "decoding ./output_EICROC0/radioactiveSourceData/vth_global_${1}_q_inj_0_CALIBRATED.dta"
    filefolder="./output_EICROC0/radioactiveSourceData/"
    filename="vth_global_${1}_q_inj_0_CALIBRATED"
    ../ZCU106/decoder -E < ${filefolder}${filename}.dta > ${filefolder}${filename}.tonko
    ./convertTonkoFormatToOMEGAFormat ${filefolder}${filename}.tonko



#echo "Using threshold = ${1}"

#for i in {0..63..3}
#do
#    echo "decoding ./output_EICROC0/chargeScanData/vth_global_${1}_q_inj_${i}_vthcor_0_vrefcor_70.dta"
#    filefolder="./output_EICROC0/chargeScanData/"
#    filename="vth_global_${1}_q_inj_${i}_vthcor_0_vrefcor_70"
#    ../ZCU106/decoder -E < ${filefolder}${filename}.dta > ${filefolder}${filename}.tonko
#done

#Vth Global scan
#echo "Using charge = ${1}"

#for i in {0..500..1}
#do
#    echo "decoding ./output_EICROC0/thresholdScanData/vth_global_${i}_q_inj_${1}_vthcor_0_vrefcor_65.dta"
#    filefolder="/home/ajentsch/EICROC_BNL_Rice/src/ALEX/output_EICROC0/thresholdScanData/"
#    filename="vth_global_${i}_q_inj_${1}_vthcor_0_vrefcor_65"
#    ../ZCU106/decoder < ${filefolder}${filename}.dta > ${filefolder}${filename}.tonko
#done

#echo "Calibrated threshold scan"
#echo "Using charge = ${1}"

#for i in {0..500..1}
#do
#    echo "decoding ./output_EICROC0/thresholdScanData_calibrated/vth_global_${i}_q_inj_${1}_CALIBRATED.dta"
#    filefolder="./output_EICROC0/thresholdScanData_calibrated/"
#    filename="vth_global_${i}_q_inj_${1}_CALIBRATED"
#    ../ZCU106/decoder -E < ${filefolder}${filename}.dta > ${filefolder}${filename}.tonko
#    ./convertTonkoFormatToOMEGAFormat ${filefolder}${filename}.tonko
#done



#echo "Vth_corr scan"
#echo "Using threshold = ${1}"
#echo "Using charge = ${2}"
#echo "Using Vref_corr = ${3}"

#for i in {0..127..1}
#do
#    echo "decoding ./output_EICROC0/thresholdCorrScanData/vth_global_${1}_q_inj_${2}_vthcor_${i}_vrefcor_${3}.dta"
#    filefolder="./output_EICROC0/thresholdCorrScanData/"
#    filename="vth_global_${1}_q_inj_${2}_vthcor_${i}_vrefcor_${3}"
#    ../ZCU106/decoder -E < ${filefolder}${filename}.dta > ${filefolder}${filename}.tonko
#    ./convertTonkoFormatToOMEGAFormat ${filefolder}${filename}.tonko
#done


#vth_global_350_q_inj_60_vthcor_0_vrefcor_90

#../ZCU106/decoder -f 0

#for i in {0..500..5}
#do
#    ../ZCU106/decoder -E < ./output_EICROC0/thresholdScanData/vth_global_${i}_q_inj_6_vthcor_0_vrefcor_65.dta > ./output_EICROC0/thresholdScanData/vth_global_${i}_q_inj_6_vthcor_0_vrefcor_65.tonko
#done

######single file for testing



    #echo "decoding ./output_EICROC0/chargeScanData/vth_global_350_q_inj_63_vthcor_0_vrefcor_45.dta"
    #filefolder="./output_EICROC0/chargeScanData/"
    #filename="vth_global_350_q_inj_63_vthcor_0_vrefcor_45"
    #../ZCU106/decoder -E < ${filefolder}${filename}.dta #> ${filefolder}${filename}.tonko





