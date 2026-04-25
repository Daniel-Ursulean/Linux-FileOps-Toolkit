#!/bin/bash


function init ()
{
   mkdir -p bin src include data logs reports tmp tests doc tools
   if ! command -v gcc &> /dev/null
   then
      echo "Eroare: gcc nu este instalat."
      return 1
   fi
      echo "Structura initializata cu succes."
}

function build_rec ()
{
   local arg_dir=$1  
   for fis in "$arg_dir"/*
   do
      local cale=$fis  
      if [ -d "$cale" ]
      then
         build_rec "$cale"
      elif [[ "$cale" = *.c ]] ; then
         local base_name=${cale%.c}
         base_name=${base_name##*/}
         local object=tmp/obj/${base_name}.o
         if [ ! -e $object ] || [ $cale -nt $object ]  ; then
            mkdir -p tmp/obj
            gcc $CFLAGS -c "$cale" -o "$object"
         fi
      fi
   done
}


function build ()
{
   if [[ "$1" = "--src" ]]
   then
      if [ -n "$2" ] && [ -d "$2" ] ; then
         dir="$2"
      else
         echo "Director invalid"
         return 1
      fi
   else
      dir=src
   fi
   build_rec "$dir"

   if [ -d "tmp/obj" ]; then
      for obj in tmp/obj/main_*.o; do
         #[ -e "$obj" ] || continue
         local base_name=${obj%.o}
         base_name=${base_name##*/}
         local exe_name=${base_name#main_}
         if [ -z "$exe_name" ]; then
            continue
         fi

         mkdir -p bin
         local module_objs=$(ls tmp/obj/*.o | grep -v "main_")
         gcc $CFLAGS "$obj" $module_objs -o "bin/$exe_name"
      done
   fi
   return 0
}

function run ()
{
   if [[ $1 != "--" ]] ; then
      echo "Utilizare: run -- <exe> [args..]"
      return 1
   fi
   local nume_exe="$2"
   if [[ -z "$nume_exe" ]] ; then
      echo "Utilizare: run -- <exe> [args..]"
      return 1
   fi
   shift 2
   if [[ -x "bin/$nume_exe" ]] ; then
      "./bin/$nume_exe" "$@"
   else
      echo "Executabilul nu exista sau nu are drept de executie"
      return 1
   fi
}

function clean ()
{
   rm -f tmp/obj/*.o
   rm -f bin/*
   echo "Curatare finalizata"
}

function test ()
{
   mkdir -p reports
   touch reports/T2_tests.txt
   echo "Rezultate" > reports/T2_tests.txt
   find tests -name "*.sh" | while read -r fis
   do
      bash "$fis"
      if [ $? -ne 0 ] ; then
         echo "Test $fis: FAIL" >> reports/T2_tests.txt
      else
         echo "Test $fis: PASS" >> reports/T2_tests.txt
      fi
   done
   if grep -q "FAIL" reports/T2_tests.txt; then
      return 1
   else
      return 0
   fi
}

#main

log_file="logs/fileops_$(date "+%Y%m%d_%H%M%S").log"
start_time=$(date +%s%3N)
start_date=$(date "+%Y-%m-%d   %H:%M:%S.%3N")

mkdir -p logs

if [ $# -eq 0 ]; then
   echo "Utilizare: $0 {init|build|run|clean|test} [opțiuni]"
   exit 1
fi
com=$1

case $com in
   init)
	init
   ;;
   build)
   shift
	build "$@"
   ;;
   run)
   shift
	run "$@"
   ;;
   clean)
	clean
   ;;
   test)
	test
   ;;
   *)
	echo "Subcomanda invalida"
	exit 1
   ;;
esac
exit_code=$?

end_time=$(date +%s%3N)
end_date=$(date "+%Y-%m-%d   %H:%M:%S.%3N")
runtime=$((end_time - start_time))

echo "Subcomanda rulata: $com" > "$log_file"
echo "Start: $start_date" >> "$log_file"
echo "Final: $end_date" >> "$log_file"
durata=$(printf "%d.%03d" $((runtime/1000)) $((runtime%1000)))
echo "Durata: $durata secunde" >> "$log_file"
echo "Exit code: $exit_code" >> "$log_file"

exit $exit_code
